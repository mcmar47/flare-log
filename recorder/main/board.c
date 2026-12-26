#include "board.h"
#include "config.h"
#include "core.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_lcd_gc9107.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lvgl_port.h"
#include "led_strip.h"

enum { BAT_EN = 2, KEY_PLUS = 4, KEY_PWR = 5, SPEAKER_AMP = 7, MCLK = 8, SCLK = 9, LRCK = 10, MIC_DATA = 11, LCD_CS = 21, LCD_CLK = 38,
       LCD_DATA = 39, LCD_RST = 40, I2C_SCL = 41, I2C_SDA = 42, LCD_DC = 45, LCD_BL = 46, LED_DATA = 48, LEDS = 8 };

static led_strip_handle_t strip;
static esp_codec_dev_handle_t mic;

static void pins(void) {
  // Hold the battery switch on first, or the board turns off when the power button is let go.
  gpio_config_t out = { .mode = GPIO_MODE_OUTPUT, .pin_bit_mask = 1ULL << BAT_EN | 1ULL << SPEAKER_AMP };
  gpio_config(&out);
  gpio_set_level(BAT_EN, 1);
  gpio_set_level(SPEAKER_AMP, 0); // the speaker isn't used
  gpio_config_t in = { .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE, .pin_bit_mask = 1ULL << KEY_PLUS | 1ULL << KEY_PWR };
  gpio_config(&in);
}

bool button_down(void) { return !gpio_get_level(KEY_PLUS); }
bool power_button_down(void) { return !gpio_get_level(KEY_PWR); }
void power_off(void) { gpio_set_level(BAT_EN, 0); }

void screen_brightness(int percent) {
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, percent * 1023 / 100);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static void screen(void) {
  ledc_timer_config_t timer = { .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = LEDC_TIMER_0, .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = 5000, .clk_cfg = LEDC_AUTO_CLK };
  ESP_ERROR_CHECK(ledc_timer_config(&timer));
  ledc_channel_config_t channel = { .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0, .gpio_num = LCD_BL };
  ESP_ERROR_CHECK(ledc_channel_config(&channel));

  spi_bus_config_t bus = { .sclk_io_num = LCD_CLK, .mosi_io_num = LCD_DATA, .miso_io_num = -1, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 128 * 32 * 2 };
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  esp_lcd_panel_io_handle_t io;
  esp_lcd_panel_io_spi_config_t io_cfg = { .cs_gpio_num = LCD_CS, .dc_gpio_num = LCD_DC, .spi_mode = 0, .pclk_hz = 40 * 1000 * 1000, .trans_queue_depth = 10, .lcd_cmd_bits = 8, .lcd_param_bits = 8 };
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io));
  esp_lcd_panel_handle_t panel;
  esp_lcd_panel_dev_config_t cfg = { .reset_gpio_num = LCD_RST, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR, .bits_per_pixel = 16 };
  ESP_ERROR_CHECK(esp_lcd_new_panel_gc9107(io, &cfg, &panel));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, 2, 1));
  ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
  ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

  lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
  ESP_ERROR_CHECK(lvgl_port_init(&port));
  lvgl_port_display_cfg_t display = { .io_handle = io, .panel_handle = panel, .buffer_size = 128 * 32, .double_buffer = true, .hres = 128, .vres = 128,
    .rotation = { .mirror_x = true, .mirror_y = true }, .color_format = LV_COLOR_FORMAT_RGB565, .flags = { .buff_dma = true, .swap_bytes = true } };
  assert(lvgl_port_add_disp(&display));
}

void lights(uint8_t r, uint8_t g, uint8_t b) {
  for (int i = 0; i < LEDS; i++) led_strip_set_pixel(strip, i, r, g, b);
  led_strip_refresh(strip);
}

static void microphones(void) {
  i2c_master_bus_handle_t i2c;
  i2c_master_bus_config_t i2c_cfg = { .i2c_port = I2C_NUM_0, .sda_io_num = I2C_SDA, .scl_io_num = I2C_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true };
  ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_cfg, &i2c));

  // A quarter of a second of buffering, so saving to flash or a busy Wi-Fi moment doesn't lose sound.
  i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan.dma_desc_num = 8; chan.dma_frame_num = 500;
  i2s_chan_handle_t rx;
  ESP_ERROR_CHECK(i2s_new_channel(&chan, NULL, &rx));
  i2s_std_config_t std = { .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE), .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = { .mclk = MCLK, .bclk = SCLK, .ws = LRCK, .dout = I2S_GPIO_UNUSED, .din = MIC_DATA } };
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx, &std));

  audio_codec_i2s_cfg_t data = { .port = I2S_NUM_0, .rx_handle = rx };
  audio_codec_i2c_cfg_t ctrl = { .addr = ES7210_CODEC_DEFAULT_ADDR, .bus_handle = i2c };
  // Inputs 1 and 2 are the microphones. Input 3 is wired to the speaker output and 4 is unused.
  es7210_codec_cfg_t adc = { .ctrl_if = audio_codec_new_i2c_ctrl(&ctrl), .mic_selected = ES7210_SEL_MIC1 | ES7210_SEL_MIC2 };
  esp_codec_dev_cfg_t dev = { .dev_type = ESP_CODEC_DEV_TYPE_IN, .codec_if = es7210_codec_new(&adc), .data_if = audio_codec_new_i2s_data(&data) };
  mic = esp_codec_dev_new(&dev);
  assert(mic);
  esp_codec_dev_sample_info_t format = { .bits_per_sample = 16, .channel = 2, .sample_rate = RATE };
  ESP_ERROR_CHECK(esp_codec_dev_open(mic, &format));
  ESP_ERROR_CHECK(esp_codec_dev_set_in_gain(mic, MIC_GAIN_DB));
}

void mic_read(int16_t *stereo, size_t frames) { ESP_ERROR_CHECK(esp_codec_dev_read(mic, stereo, frames * 4)); }

void board_init(void) {
  pins();
  led_strip_config_t leds = { .strip_gpio_num = LED_DATA, .max_leds = LEDS, .led_model = LED_MODEL_WS2812, .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB };
  led_strip_rmt_config_t rmt = { .resolution_hz = 10 * 1000 * 1000 };
  ESP_ERROR_CHECK(led_strip_new_rmt_device(&leds, &rmt, &strip));
  lights(0, 0, 0);
  screen();
  microphones();
}
