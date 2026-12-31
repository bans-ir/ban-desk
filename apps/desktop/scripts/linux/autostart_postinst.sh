#!/bin/sh
# Never create a new autostart preference during installation.
if [ "$1" = configure ] && [ -d /run/systemd/system ]; then
    systemctl daemon-reload
    if [ -n "${2:-}" ]; then
        systemctl stop 'bandesk-x11-profile@*.service'
        systemctl try-restart 'bandesk-x11-login@*.service'
    fi
fi

# dpkg supplies the previous version for upgrades. User startup entries must
# be written as their owners, including when apt runs without a desktop login.
[ "$1" = configure ] && [ -n "${2:-}" ] || exit 0
runuser_bin=/usr/sbin/runuser
[ -x "$runuser_bin" ] || runuser_bin=/sbin/runuser
while IFS=: read -r account _ uid _ _ user_dir _; do
    [ "$uid" -gt 0 ] && [ -n "$user_dir" ] || continue
    [ -f "$user_dir/.cache/BanDesk/config.ini" ] ||
        [ -f "$user_dir/.config/autostart/BanDesk.desktop" ] || continue
    "$runuser_bin" -u "$account" -- /usr/bin/env -i HOME="$user_dir" PATH=/usr/bin:/bin \
        /usr/bin/bandesk --autostart-migrate ||
        echo "BanDesk will retry startup migration on the next launch for $account." >&2
done < /etc/passwd
if [ -d /run/systemd/system ]; then
    /usr/lib/bandesk/bandesk-x11-autostart migrate ||
        echo "Could not migrate BanDesk X11 autostart. Check the autostart setting." >&2
fi
exit 0
