# Starts ndd, the screensaver, when a bash prompt has been left alone for a while.
#
# In ~/.bashrc:
#
#     NDD_IDLE=300              # seconds, default 600
#     NDD_ARGS=(--every 5)      # options for ndd, if any
#     source ~/.local/share/ndd/idle.bash
#
# Idle means: no key pressed and nothing printed in this terminal, with the shell
# waiting at its prompt. It never starts while a command is running. A command that
# is typed but not yet entered is still there afterwards.
#
# How it works: a small background process sleeps most of the time, and looks at when
# the terminal was last used. When that is long enough ago it sends the shell an ALRM
# signal. ALRM, because bash handles it at once: with most other signals it waits for
# Enter. `ndd_idle_off` stops it for this shell.

# Seconds since the terminal was last used; fails unless the shell is at its prompt.
# With the argument `keys`, output does not count as use.
_ndd_quiet_for() {
    local stat fields used now
    # The shell is at its prompt when its process group owns the terminal. The name in
    # the second field may contain spaces, so skip past it.
    { read -r stat < "/proc/$$/stat"; } 2>/dev/null || return 1
    read -ra fields <<< "${stat##*) }"
    [[ ${fields[2]} == "${fields[5]}" ]] || return 1
    # Last read (keys) or last write (output), whichever is later.
    used=$(stat -c '%X %Y' "$_ndd_tty" 2>/dev/null) || return 1
    [[ $1 == keys ]] && used="${used% *} 0"
    printf -v now '%(%s)T' -1
    echo $(( now - (${used% *} > ${used#* } ? ${used% *} : ${used#* }) ))
}

_ndd_watch() {
    local idle=$1 quiet pause
    while kill -0 $$ 2>/dev/null; do
        pause=15                                    # a command is running
        if quiet=$(_ndd_quiet_for); then
            if (( quiet >= idle )); then
                kill -ALRM $$ 2>/dev/null
            else
                pause=$(( idle - quiet < 60 ? idle - quiet : 60 ))
            fi
        fi
        sleep "$pause"
    done
}

_ndd_run() {
    local quiet
    # A key may have been pressed just before the signal came. Output says nothing here:
    # bash itself writes to the terminal when it gets the signal.
    quiet=$(_ndd_quiet_for keys) && (( quiet >= ${NDD_IDLE:-600} )) || return
    command ndd "${NDD_ARGS[@]}"
}

ndd_idle_off() {
    [[ -n $_ndd_pid ]] && kill "$_ndd_pid" 2>/dev/null
    unset _ndd_pid
    trap - ALRM
}

# Only for interactive shells in a terminal, and only one watcher per shell.
if [[ $- == *i* && -t 0 && -t 1 && -z $_ndd_pid ]]; then
    if [[ ! ${NDD_IDLE:-600} =~ ^[1-9][0-9]*$ ]]; then
        echo "idle.bash: NDD_IDLE must be a number of seconds, not '$NDD_IDLE'" >&2
    elif ! type -P ndd >/dev/null; then
        echo "idle.bash: ndd not found in PATH" >&2
    else
        _ndd_tty=$(tty)
        trap _ndd_run ALRM
        # The inner & keeps job control from mentioning it. Nothing stays open, so the
        # terminal can close at any time.
        _ndd_pid=$(_ndd_watch "${NDD_IDLE:-600}" </dev/null >/dev/null 2>&1 & echo $!)
    fi
fi
