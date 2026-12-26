#!/bin/bash
# usage: serve.sh port cmd...   fresh database, own state folder, stops its own server
cd "$(dirname "$0")"; export CI=1 WRANGLER_SEND_METRICS=false; port=$1; shift; st=.state$port; rm -rf $st
npx wrangler@latest d1 execute flare-log --local --persist-to $st --file ../schema.sql >/dev/null 2>&1
npx wrangler@latest dev --port $port --inspector-port $((port+400)) --local --persist-to $st > dev$port.log 2>&1 & P=$!
for i in $(seq 40); do curl -s -o /dev/null localhost:$port/ && break; sleep .5; done
cd ..; "$@"; echo "exit $?"; pkill -P $P; kill $P 2>/dev/null
