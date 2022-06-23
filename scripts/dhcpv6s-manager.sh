#!/bin/sh
ulimit -c unlimited
name_s="dhcpv6s-manager"
name_s_pid="`pgrep ${name_s}`"
name_c="tr181-dhcpv6client"
name_c_pid="`pgrep ${name_c}`"

case $1 in
    start|boot)
        if [ -z "${name_s_pid}" ] && [ -z "${name_c_pid}" ]; then
            ${name_s} -D
        fi
        ;;
    stop)
        if [ -n "${name_s_pid}" ]; then
            kill ${name_s_pid}
        elif [ -n "${name_c_pid}" ]; then
            kill ${name_c_pid}
        fi
        ;;
    debuginfo)
        ubus-cli "DHCPv6.?"
        ;;
    restart)
        $0 stop
        sleep 1
        $0 start
        ;;
    *)
        echo "Usage : $0 [start|boot|stop|debuginfo|restart]"
        ;;
esac
