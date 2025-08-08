#!/bin/sh /etc/rc.common

. /usr/lib/amx/scripts/amx_procd_init_functions.sh

[ -f /etc/environment ] && source /etc/environment
ulimit -c ${ULIMIT_CONFIGURATION:-0}

START=START_ORDER
STOP=STOP_ORDER
USE_PROCD=1

name="dhcpv6s-manager"
PROG="/usr/bin/dhcpv6s-manager"
datamodel_root=""
PROG_OPTIONS=""

#Guideline- uncomment this function and place the instructions
#for functionality to execute before starting this service
#End

#preservice_hook() {
#    logger -s "pre-service hook ${name}"
#}

#Guideline- uncomment this function and place the instructions
#for functionality to execute after stopping this service
#End

postservice_hook() {
    logger -s "post-service hook ${name}"
    if [ -f "/var/run/${name}.pid" ]; then
        kill $(cat "/var/run/${name}.pid")
    fi
}

start_service() {
    register_service ${name} ${PROG} ${PROG_OPTIONS}
}

stop_service() {
    deregister_service ${name}
    postservice_hook
}

restart() {
    stop
    sleep 1
    start
}

debuginfo() {
    ubus-cli "DHCPv6Server.?"
}