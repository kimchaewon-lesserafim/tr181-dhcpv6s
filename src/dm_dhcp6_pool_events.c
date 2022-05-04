/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2022 SoftAtHome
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

#include <stdlib.h>
#include <string.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "dm_dhcp6.h"
#include "dhcp6_dm_mngr.h"
#include "dhcp6_server_info.h"
#include "firewall.h"

#define ME "dm"

amxd_status_t set_alias(amxc_var_t* params) {
    amxd_status_t status = amxd_status_unknown_error;
    char* alias = NULL;
    char* ptr = NULL;

    when_null(params, exit);

    alias = amxc_var_dyncast(cstring_t, GET_ARG(params, "Alias"));
    when_null_trace(alias, exit, ERROR, "Unable to get Alias.");
    ptr = strstr(alias, "-");
    if(ptr != NULL) {
        *ptr = '_';
        while((ptr = strstr(ptr, "-"))) {
            *ptr = '_';
        }
        amxc_var_add_key(cstring_t, params, "dhcpv6s181alias", GET_CHAR(params, "Alias"));
        amxc_var_set(cstring_t, GET_ARG(params, "Alias"), alias);
    }
    status = amxd_status_ok;
exit:
    free(alias);
    return status;
}

amxd_status_t sync_pool_status(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_unknown_error;
    server_info_t* info = (server_info_t*) pool->priv;
    char* controller = NULL;
    amxc_var_t* params = NULL;
    amxc_var_t ret;
    amxc_var_t data;
    amxc_var_init(&ret);
    amxc_var_init(&data);

    when_null(pool, exit);
    when_null_trace(info, exit, ERROR, "Cannot get controller from pool.");

    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    params = amxc_var_add_key(amxc_htable_t, &data, PARAMS, NULL);
    amxd_object_get_params(pool, params, amxd_dm_access_protected);
    status = set_alias(params);
    when_failed_trace(status, exit, ERROR, "Unable to set alias.");
    amxc_var_add_key(bool, params, "StartService", (info->flags.all_flags & INFO_FLAG_START_SERVICE) == INFO_FLAG_START_SERVICE);
    controller = amxd_object_get_value(cstring_t, info->obj, "Controller", NULL);
    when_null_trace(controller, exit, ERROR, "Cannot get controller from pool.");
    status = amxm_execute_function(controller,
                                   MOD_DHCPV6S_UCI,
                                   "update-pool",
                                   &data,
                                   &ret);
    info->flags.bit.serv_ok = status == amxd_status_ok;

    if(info->flags.all_flags == INFO_FLAG_ALL_ENABLE) {
        amxd_object_set_value(cstring_t, pool, "Status", "Enabled");
    } else {
        amxd_object_set_value(cstring_t, pool, "Status", "Error_Misconfigured");
    }
    if(!info->flags.bit.enable) {
        amxd_object_set_value(cstring_t, pool, "Status", "Disabled");
    }

exit:
    free(controller);
    amxc_var_clean(&data);
    amxc_var_clean(&ret);
    return status;
}

amxd_status_t enable_pool(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_ok;
    char* interface = NULL;
    char* iface_alias = NULL;
    server_info_t* info = NULL;

    if(info == NULL) {
        server_info_create(pool);
    }
    info = (server_info_t*) pool->priv;
    info->flags.bit.enable = 1;
    interface = amxd_object_get_value(cstring_t, pool, "Interface", NULL);
    when_null_trace(interface, exit, ERROR, "Cannot get interface from pool.");
    uint32_t max = 0;
    if(*interface != 0) {
        iface_alias = dm_mngr_get_interface_alias(interface);
    }
    if(iface_alias == NULL) {
        amxd_object_set_value(cstring_t, pool, "Interface", "");
        info->flags.bit.intf_exist = 0;
    } else {
        max = dm_mngr_pool_interface_matches(interface);
        firewall_open_dhcp_port(iface_alias, interface, max);
        info->flags.bit.intf_exist = 1;
        server_info_enable(pool);
    }
exit:
    free(interface);
    free(iface_alias);
    return status;
}

amxd_status_t disable_pool(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_unknown_error;
    server_info_t* info = NULL;
    char* interface = NULL;

    if(pool->priv == NULL) {
        server_info_create(pool);
    }
    info = (server_info_t*) pool->priv;
    when_null_trace(info, exit, ERROR, "Cannot get info.");
    info->flags.bit.enable = 0;
    interface = amxd_object_get_value(cstring_t, pool, "Interface", NULL);
    when_null_trace(interface, exit, ERROR, "Cannot get interface from pool.");
    firewall_close_dhcp_port(interface);
    server_info_disable(pool);
    info->flags.all_flags = 0;
    status = sync_pool_status(pool);
exit:
    free(interface);
    return status;
}

void _dhcpv6s_enable_changed(UNUSED const char* const event_name,
                             const amxc_var_t* const event_data,
                             UNUSED void* const priv) {
    bool enable = false;
    amxd_status_t status = amxd_status_unknown_error;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* obj = amxd_dm_signal_get_object(dm, event_data);

    when_null_trace(obj, exit, ERROR, "Cannot get object");
    enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}

void _dhcpv6s_interface_changed(UNUSED const char* const event_name,
                                const amxc_var_t* const event_data,
                                UNUSED void* const priv) {
    amxd_status_t status = amxd_status_unknown_error;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* obj = amxd_dm_signal_get_object(dm, event_data);

    when_null_trace(obj, exit, ERROR, "Cannot get object");
    status = disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to disable pool.");
    bool enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}

void _dhcpv6s_pool_added(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {
    amxd_status_t status = amxd_status_unknown_error;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* templ = amxd_dm_signal_get_object(dm, event_data);
    amxd_object_t* obj = amxd_object_get_instance(templ, NULL, GET_UINT32(event_data, "index"));

    when_null_trace(obj, exit, ERROR, "Cannot get object.");
    bool enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}
