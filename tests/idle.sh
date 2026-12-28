#!/bin/bash
# Checks contrib/idle.bash in a real shell, in a private tmux server.
cd "$(dirname "$0")/.." || exit 1
if ! command -v tmux >/dev/null; then
    echo "skip idle: needs tmux"
    exit 0
fi

dir=$(mktemp -d) failed=0
tmx() { tmux -L "ndd-test-$$" "$@"; }
trap 'tmx kill-server 2>/dev/null; rm -rf "$dir"' EXIT

cat > "$dir/rc" <<EOF
PATH=$PWD:\$PATH PS1='ready> ' NDD_IDLE=10 NDD_ARGS=(--demo -t city)
source $PWD/contrib/idle.bash
EOF

expect() {      # expect yes|no pane what
    local now=no
    pgrep -P "$(tmx display -p -t "$2" '#{pane_pid}')" -x ndd >/dev/null && now=yes
    if [[ $now == "$1" ]]; then echo "ok   idle: $3"; else echo "FAIL idle: $3"; failed=1; fi
}
check() {       # check what command...
    local what=$1
    shift
    if "$@" >/dev/null; then echo "ok   idle: $what"; else echo "FAIL idle: $what"; failed=1; fi
}

for pane in prompt command; do
    tmx -f /dev/null new-session -d -x 80 -y 24 -s $pane "bash --rcfile $dir/rc -i"
done
sleep 1
shell=$(tmx display -p -t prompt '#{pane_pid}')
tmx send-keys -t prompt 'echo half'
tmx send-keys -t command 'sleep 27; echo finished' Enter
sleep 5
expect no prompt "does not start too early"
sleep 19        # the clock of a terminal is only good to 8 seconds
expect yes prompt "starts when a prompt is left alone"
expect no command "does not start while a command runs"
tmx send-keys -t prompt x
sleep 1
expect no prompt "one key ends it"
tmx send-keys -t prompt ' done' Enter
sleep 6
check "the half-typed command is still there" grep -qx 'half done' <(tmx capture-pane -p -t prompt)
expect no command "does not start right after a long command"
watcher=$(pgrep -f "bash --rcfile $dir/rc" | grep -vx "$shell" | head -1)
check "the watcher runs" test -n "$watcher"
tmx kill-session -t prompt
tmx kill-session -t command
for (( i = 0; i < 25; i++ )); do
    pgrep -f "bash --rcfile $dir/rc" >/dev/null || break
    sleep 1
done
check "nothing is left behind when the shell ends" test $i -lt 25
exit $failed
