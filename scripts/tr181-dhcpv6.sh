#!/bin/sh

name="tr181-dhcpv6"

case $1 in
    start|boot)
        ${name} &
        ;;
    stop)
        if [ -f /var/run/${name}.pid ]; then
            kill `cat /var/run/${name}.pid`
        else
            killall ${name}
	fi
        ;;
    restart)
        $0 stop
        $0 start
        ;;
    *)
        echo "Usage : $0 [start|boot|stop|restart]"
        ;;
esac
