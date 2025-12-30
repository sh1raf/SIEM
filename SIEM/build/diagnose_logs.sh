#!/bin/bash
echo "=== Log Files Diagnostic ==="
echo ""

echo "1. Current user and permissions:"
echo "   User: $(whoami)"
echo "   UID: $(id -u)"
echo "   GID: $(id -g)"
echo "   Groups: $(groups)"
echo ""

echo "2. Checking common log files:"
check_log() {
    if [ -e "$1" ]; then
        if [ -f "$1" ]; then
            perms=$(stat -c "%A" "$1" 2>/dev/null)
            size=$(stat -c "%s" "$1" 2>/dev/null)
            readable=""
            if [ -r "$1" ]; then
                readable="✓ READABLE"
            else
                readable="✗ NOT READABLE"
            fi
            echo "   ✓ $1 (${perms}, ${size} bytes) $readable"
        elif [ -d "$1" ]; then
            echo "   ⓘ $1 is a directory"
        fi
    else
        echo "   ✗ $1 does not exist"
    fi
}

check_log "/var/log/audit/audit.log"
check_log "/var/log/syslog"
check_log "/var/log/auth.log"
check_log "/var/log/messages"
check_log "/var/log/kern.log"
check_log "/var/log/daemon.log"
echo ""

echo "3. Checking /var/log directory:"
ls -la /var/log/ | grep -E "\.log$|auth|syslog|audit" | head -10
echo ""

echo "4. Testing read access (as current user):"
test_read() {
    if head -1 "$1" 2>/dev/null >/dev/null; then
        echo "   ✓ Can read $1"
    else
        echo "   ✗ Cannot read $1"
    fi
}

test_read "/var/log/audit/audit.log"
test_read "/var/log/syslog"
echo ""

echo "5. Home directory and shell history:"
echo "   HOME: $HOME"
if [ -n "$HOME" ]; then
    check_log "$HOME/.bash_history"
    check_log "$HOME/.zsh_history"
fi
echo ""

echo "6. Disk usage of /var/log:"
du -sh /var/log/ 2>/dev/null || echo "   No permission to check"
