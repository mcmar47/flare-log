#include "net.h"
#include "config.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include <string.h>
#include <time.h>

static volatile bool joined;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) joined = true;
  else if (id == WIFI_EVENT_STA_START) esp_wifi_connect();
  else if (id == WIFI_EVENT_STA_DISCONNECTED) { joined = false; vTaskDelay(pdMS_TO_TICKS(2000)); esp_wifi_connect(); }
}

void net_init(void) {
  esp_err_t err = nvs_flash_init(); // the radio keeps its calibration here
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) { ESP_ERROR_CHECK(nvs_flash_erase()); err = nvs_flash_init(); }
  ESP_ERROR_CHECK(err);
  setenv("TZ", TIME_ZONE, 1); tzset();
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_sta();
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&init));
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
  wifi_config_t wifi = { .sta = { .ssid = WIFI_NAME, .password = WIFI_PASSWORD, .scan_method = WIFI_ALL_CHANNEL_SCAN, .sort_method = WIFI_CONNECT_AP_BY_SIGNAL } };
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
  ESP_ERROR_CHECK(esp_wifi_start());
  esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
  ESP_ERROR_CHECK(esp_netif_sntp_init(&sntp));
}

bool net_ready(void) { return joined && time(NULL) > 1767225600; } // 2026 or later

verdict_t net_send(const note_t *note) {
  static const char *const KEYS[][2] = { KEY_HEADERS };
  esp_http_client_config_t cfg = { .url = NOTES_URL, .method = HTTP_METHOD_POST, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 15000,
    .disable_auto_redirect = true, .buffer_size_tx = 2048 };
  esp_http_client_handle_t http = esp_http_client_init(&cfg);
  if (!http) return TRY_AGAIN;
  esp_http_client_set_header(http, "Content-Type", "audio/wav");
  esp_http_client_set_header(http, "X-App", "1");
  esp_http_client_set_header(http, "X-Person", DEVICE);
  esp_http_client_set_header(http, "X-Note-Id", note->id); // the same id every time, so sending twice can't make two notes
  if (note->at[0]) esp_http_client_set_header(http, "X-Recorded-At", note->at);
  for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++) esp_http_client_set_header(http, KEYS[i][0], KEYS[i][1]);

  uint8_t head[WAV_HEADER];
  wav_header(head, note->bytes);
  int status = 0; char body[256] = "";
  bool ok = esp_http_client_open(http, WAV_HEADER + note->bytes) == ESP_OK && esp_http_client_write(http, (char *)head, WAV_HEADER) == WAV_HEADER;
  for (uint32_t at = 0; ok && at < note->bytes;) {
    int n = esp_http_client_write(http, (const char *)note->pcm + at, note->bytes - at < 4096 ? note->bytes - at : 4096);
    if (n <= 0) ok = false; else at += n;
  }
  // Even if sending broke off, the server may have answered early (a refused key, for instance).
  if (esp_http_client_fetch_headers(http) >= 0) { status = esp_http_client_get_status_code(http); int n = esp_http_client_read_response(http, body, sizeof body - 1); body[n > 0 ? n : 0] = 0; }
  esp_http_client_cleanup(http);
  ESP_LOGI("net", "sent %lu bytes, status %d", (unsigned long)note->bytes, status); // never log what the server says about a note
  return judge(status, body);
}
