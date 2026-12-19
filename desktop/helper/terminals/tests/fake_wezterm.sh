#!/bin/sh
# Stand-in for `wezterm` in tests. Reads fixtures from $FAKE_WEZ_DIR and logs calls.
[ "$1" = cli ] && [ "$2" = --no-auto-start ] || { echo "missing --no-auto-start: $*" >> "$FAKE_WEZ_LOG"; exit 3; }
shift 2
set -- cli "$@"
echo "$* SOCK=${WEZTERM_UNIX_SOCKET:-none}" >> "$FAKE_WEZ_LOG"
case "$1 $2" in
  "cli list") cat "$FAKE_WEZ_DIR/$FAKE_WEZ_LIST" ;;
  "cli list-clients") cat "$FAKE_WEZ_DIR/wez_clients.json" ;;
  "cli get-text")
    [ "$3" = "--pane-id" ] || exit 2
    printf 'pane %s says hello world\n\n  second line with words\n' "$4" ;;
  *) exit 1 ;;
esac
