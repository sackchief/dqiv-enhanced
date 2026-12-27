#!/bin/sh
# Every headless baseline. Run after every change: tests/run_all.sh
cd "$(dirname "$0")/.."
rc=0
tests/function_map.sh || rc=1
tests/boot_title.sh || rc=1
tests/new_game.sh || rc=1
tests/party_chat.sh || rc=1
tests/report_replay.sh || rc=1
exit $rc
