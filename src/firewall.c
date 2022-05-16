/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include "firewall.h"
#include <stdio.h>

// sahtrace
#define ME "firewall"

static amxb_bus_ctx_t* bus = NULL;
static amxc_var_t* services = NULL;

static amxb_bus_ctx_t* get_bus(void) {
    if(bus == NULL) {
        bus = amxb_be_who_has(FIREWALL_OBJECT);
    }
    return bus;
}

int firewall_open_dhcp_port(const char* alias, const char* interface, uint32_t max_instances) {
    amxc_var_t args;
    amxc_var_t ret;
    amxc_var_t* service = NULL;
    amxc_string_t alias_str;
    amxc_string_t interface_path;

    amxc_var_init(&args);
    amxc_var_init(&ret);
    amxc_string_init(&alias_str, 0);
    amxc_string_init(&interface_path, 0);

    when_str_empty(interface, exit);

    amxc_string_appendf(&alias_str, FW_ALIAS_PREFIX "%s", alias);

    SAH_TRACEZ_INFO(ME, "opening firewall port %d on interface[%s]", DHCP6_SERVER_PORT, interface);

    if(services == NULL) {
        if(amxc_var_new(&services) != 0) {
            SAH_TRACEZ_WARNING(ME, "failed to create database");
            goto exit;
        }
        amxc_var_set_type(services, AMXC_VAR_ID_HTABLE);
    }
    service = amxc_var_get_key(services, amxc_string_get(&alias_str, 0), AMXC_VAR_FLAG_DEFAULT);
    if(service != NULL) {
        uint32_t value = 0;
        SAH_TRACEZ_WARNING(ME, "found existing firewall service with alias[%s]", amxc_string_get(&alias_str, 0));
        amxc_var_t* instances = GET_ARG(service, "instances");
        value = (amxc_var_constcast(uint32_t, instances) + 1);
        amxc_var_set(uint32_t, instances, (value > max_instances) ? max_instances : value);
        goto exit;
    }

    amxc_string_setf(&interface_path, "Device.%s", interface);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "alias", amxc_string_get(&alias_str, 0));
    amxc_var_add_key(cstring_t, &args, "interface", amxc_string_get(&interface_path, 0));
    amxc_var_add_key(cstring_t, &args, "protocol", "17"); // Only UDP
    amxc_var_add_key(uint32_t, &args, "destinationPort", DHCP6_SERVER_PORT);
    amxc_var_add_key(uint32_t, &args, "ipversion", 6);
    amxc_var_add_key(bool, &args, "enable", true);

    if(AMXB_STATUS_OK != amxb_call(get_bus(), FIREWALL_OBJECT, "setService", &args, &ret, 5)) {
        SAH_TRACEZ_ERROR(ME, "failed to open firewall port on interface[%s]", interface);
        goto exit;
    }

    service = amxc_var_add_key(amxc_htable_t, services, amxc_string_get(&alias_str, 0), NULL);
    amxc_var_add_key(cstring_t, service, "interface", interface);
    amxc_var_add_key(uint32_t, service, "instances", 1);
    SAH_TRACEZ_INFO(ME, "added firewall service[%s]", amxc_string_get(&alias_str, 0));

exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    amxc_string_clean(&alias_str);
    amxc_string_clean(&interface_path);
    return 0;
}

void firewall_close_dhcp_port(const char* interface) {
    SAH_TRACEZ_INFO(ME, "closing firewall port %d for %s", DHCP6_SERVER_PORT,
                    (interface == NULL) ? "all interfaces" : interface);

    amxc_var_for_each(var, services) {
        amxc_var_t args;
        amxc_var_t ret;
        uint32_t instances = GET_UINT32(var, "instances");
        const char* srv_interface = GET_CHAR(var, "interface");
        const char* alias = amxc_var_key(var);
        amxc_var_init(&args);
        amxc_var_init(&ret);

        if((interface != NULL) &&
           (strcmp(srv_interface, interface) != 0)) {
            // do not delete this one
            continue;
        }

        instances -= 1;
        if(instances == 0) {
            // delete service if interface name is found or if interface == NULL

            amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
            amxc_var_add_key(cstring_t, &args, "alias", alias);
            if(AMXB_STATUS_OK != amxb_call(get_bus(), FIREWALL_OBJECT, "deleteService", &args, &ret, 5)) {
                SAH_TRACEZ_ERROR(ME, "failed to remove firewall service[%s]", alias);
                goto loop;
            }
            amxc_var_take_it(var);
            amxc_var_delete(&var);

            SAH_TRACEZ_INFO(ME, "removed firewall service[%s]", alias);
        } else {
            // more Pools activated this rule, can't remove still
            amxc_var_t* insts = GET_ARG(var, "instances");
            amxc_var_set(uint32_t, insts, instances);
        }
loop:
        amxc_var_clean(&args);
        amxc_var_clean(&ret);
    }
}

void firewall_cleanup(void) {
    firewall_close_dhcp_port(NULL);

    // all key value pairs have been handled, destroy the database
    amxc_var_delete(&services);
    services = NULL;
}
