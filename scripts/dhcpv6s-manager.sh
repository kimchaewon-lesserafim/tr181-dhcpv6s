#!/bin/sh
[ -f /etc/environment ] && source /etc/environment
ulimit -c ${ULIMIT_CONFIGURATION:-0}
name_s="dhcpv6s-manager"
name_c="tr181-dhcpv6client"
#client and manager share the smae pidfile. only one should be started at once
name_pid="tr181-dhcpv6"
pid_file="/var/run/${name_pid}.pid"

case $1 in
    start|boot)
        if [ ! -f $pid_file ]; then
            ${name_s} -D
        fi
        ;;
    stop|shutdown)
        if [ -f $pid_file ]; then
            kill `cat $pid_file`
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
        echo "Usage : $0 [start|boot|stop|shutdown|debuginfo|restart]"
        ;;
esac
