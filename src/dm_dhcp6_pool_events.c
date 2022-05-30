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

/**
 * @brief
 * Set the alias parameter to be compatible with uci alias.
 *
 * @param params The htable variant with an Alias filed to be changed.
 * @return amxd_status_ok if the Alias filed is correctly changed.
 */
amxd_status_t set_alias(amxc_var_t* params) {
    int status = -1;
    const char* alias = NULL;
    amxc_string_t alias_string;

    amxc_string_init(&alias_string, 0);

    when_null_trace(params, exit, ERROR, "Cannot get parameter htable.");

    alias = GET_CHAR(params, "Alias");
    when_null_trace(alias, exit, ERROR, "Unable to get Alias from parameter.");

    amxc_string_set(&alias_string, alias);
    amxc_string_replace(&alias_string, "-", "_", UINT32_MAX);

    amxc_var_add_key(cstring_t, params, "dhcpv6s181alias", alias);
    status = amxc_var_push_amxc_string_t(GET_ARG(params, "Alias"), &alias_string);
    when_failed_trace(status, exit, ERROR, "Unable to push alias in parameters.");

    status = amxd_status_ok;
exit:
    amxc_string_clean(&alias_string);
    return status;
}

/**
 * @brief
 * Fill the buffer with a list of DNS server IP.
 *
 * /!\ for now, only the lan IPv6 addresses are given /!\
 *
 * @param buffer Buffer to fill with DNS IP.
 */
static void get_dns_servers(amxc_var_t* buffer, server_info_t* info) {
    amxc_var_t* lan6_addr = NULL;

    when_null_trace(buffer, exit, ERROR, "Buffer not initialised.");

    amxc_var_set_type(buffer, AMXC_VAR_ID_LIST);

    lan6_addr = netmodel_getAddrs(info->intf_path, "ipv6", netmodel_traverse_down);

    amxc_var_for_each(addr, lan6_addr) {
        amxc_var_add(cstring_t, buffer, GET_CHAR(addr, "Address"));
    }
exit:
    return;
}

/**
 * @brief
 * Fill the buffer with a list of NTP server IP.
 *
 * /!\ NTP server not yet imported on odhcpd /!\
 * actual version : 6594c6b182a9065570316cf3a7a6a72a7afda150
 * version needed : 860ca900e41c5d0f98cc85e67b39977f6f2cb355
 *
 * /!\ for now, only the lan IPv6 addresses are given /!\
 *
 * @param buffer Buffer to fill with NTP IP.
 */
static void get_ntp_servers(amxc_var_t* buffer, server_info_t* info) {
    amxc_var_t* lan6_addr = NULL;

    when_null_trace(buffer, exit, ERROR, "Buffer not initialised.");

    amxc_var_set_type(buffer, AMXC_VAR_ID_LIST);

    lan6_addr = netmodel_getAddrs(info->intf_path, "ipv6", netmodel_traverse_down);

    amxc_var_for_each(addr, lan6_addr) {
        amxc_var_add(cstring_t, buffer, GET_CHAR(addr, "Address"));
    }
exit:
    return;
}

/**
 * @brief
 * Fill the data variable with the dhcpv6 pool server's data to be usable by the controller.
 *
 * @param data Data to be filled for the controller.
 * @param info Pool private data.
 * @return amxd_status_t 0 if all the data where successfully added.
 */
static amxd_status_t fill_data_for_controller(amxc_var_t* data, server_info_t* info) {
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* params = NULL;
    amxc_var_t dns_list;
    amxc_var_t ntp_list;

    amxc_var_init(&dns_list);
    amxc_var_init(&ntp_list);

    amxc_var_set_type(data, AMXC_VAR_ID_HTABLE);
    params = amxc_var_add_key(amxc_htable_t, data, PARAMS, NULL);
    when_null_trace(params, exit, ERROR, "Unable to add parameters key to data.");
    amxd_object_get_params(info->obj, params, amxd_dm_access_protected);
    status = set_alias(params);
    when_failed_trace(status, exit, ERROR, "Unable to set alias.");
    amxc_var_add_key(cstring_t, params, "Interface", info->intf_path);
    get_dns_servers(&dns_list, info);
    amxc_var_add_key(amxc_llist_t, params, "DNS", amxc_var_constcast(amxc_llist_t, &dns_list));
    get_ntp_servers(&ntp_list, info);
    amxc_var_add_key(amxc_llist_t, params, "NTP", amxc_var_constcast(amxc_llist_t, &ntp_list));

exit:
    amxc_var_clean(&dns_list);
    amxc_var_clean(&ntp_list);
    return status;
}

/**
 * @brief
 * Set the pool status in the data model and controller config.
 *
 * @param pool The pool amxd object with the status to be update.
 * @return amxd_status_ok if every status have been updated.
 */
amxd_status_t sync_pool_status(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_unknown_error;
    server_info_t* info = NULL;
    char* controller = NULL;
    bool enable = false;
    amxc_var_t ret;
    amxc_var_t data;

    amxc_var_init(&ret);
    amxc_var_init(&data);

    when_null_trace(pool, exit, ERROR, "Cannot get pool object.");
    info = (server_info_t*) pool->priv;
    when_null_trace(info, exit, ERROR, "Cannot get private server info from pool.");

    status = fill_data_for_controller(&data, info);
    when_failed_trace(status, exit, ERROR, "Cannot fill data for controller.");

    controller = amxd_object_get_value(cstring_t, info->obj, "Controller", NULL);
    when_null_trace(controller, exit, ERROR, "Cannot get controller from pool.");
    enable = ((info->flags.all_flags & INFO_FLAG_START_SERVICE) == INFO_FLAG_START_SERVICE);
    status = amxm_execute_function(controller,
                                   MOD_DHCPV6S_UCI,
                                   enable ? "enable-pool" : "disable-pool",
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

/**
 * @brief
 * Set up the server information private data and configure the pool to be enable.
 * It also enable DNS and NTP server if they are available.
 *
 * @param pool The amxd pool object.
 * @return amxd_status_ok if everything is well configured
 */
amxd_status_t enable_pool(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_ok;
    char* interface = NULL;
    char* iface_alias = NULL;
    server_info_t* info = NULL;
    uint32_t max = 0;

    when_null_trace(pool, exit, ERROR, "Cannot get pool object.");

    if(pool->priv == NULL) {
        server_info_create(pool);
    }

    info = (server_info_t*) pool->priv;
    when_null_trace(info, exit, ERROR, "Cannot get server info from pool object.");
    info->flags.bit.enable = 1;
    interface = amxd_object_get_value(cstring_t, pool, "Interface", NULL);
    when_null_trace(interface, exit, ERROR, "Cannot get interface from pool.");
    if(*interface != '\0') {
        info->flags.bit.intf_exist = 1;
        iface_alias = dm_mngr_get_interface_alias(interface);
        max = dm_mngr_pool_interface_matches(interface);
        status = firewall_open_dhcp_port(iface_alias, interface, max);
        when_failed_trace(status, exit, WARNING, "Unable to open firewall dhcp port");
        server_info_enable(pool);
    } else {
        info->flags.bit.intf_exist = 0;
        sync_pool_status(pool);
    }
exit:
    free(interface);
    free(iface_alias);
    return status;
}

/**
 * @brief
 * Clear the server information private data and configure the pool to be disable.
 * It also disable DNS and NTP server.
 *
 * @param pool The amxd pool object.
 * @return amxd_status_ok if everything for the pool is close.
 */
amxd_status_t disable_pool(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_unknown_error;
    server_info_t* info = NULL;
    char* interface = NULL;

    when_null_trace(pool, exit, ERROR, "Cannot get pool object.");
    if(pool->priv == NULL) {
        server_info_create(pool);
    }
    info = (server_info_t*) pool->priv;
    when_null_trace(info, exit, ERROR, "Cannot get server info from pool object.");
    info->flags.bit.enable = 0;
    interface = amxd_object_get_value(cstring_t, pool, "Interface", NULL);
    when_null_trace(interface, exit, ERROR, "Cannot get interface from pool.");
    firewall_close_dhcp_port(interface);
    server_info_disable(pool);
    info->flags.all_flags = 0;
    status = sync_pool_status(pool);
    when_failed_trace(status, exit, ERROR, "Cannot sync status.");
exit:
    free(interface);
    return status;
}

/**
 * @brief
 * Event handler function when there is a modification to the enable field of a pool.
 *
 * @param event_name Name of the event send to the object, not used.
 * @param event_data data from the called event.
 * @param priv Additionnal arguments, not used.
 */
void _dhcpv6s_enable_changed(UNUSED const char* const event_name,
                             const amxc_var_t* const event_data,
                             UNUSED void* const priv) {
    bool enable = false;
    amxd_status_t status = amxd_status_unknown_error;
    amxd_dm_t* dm = NULL;
    amxd_object_t* obj = NULL;

    SAH_TRACEZ_INFO(ME, "In enable_changed handler event function.");

    dm = dhcp6_get_dm();
    when_null_trace(dm, exit, ERROR, "Cannot get DHCPv6 data model object.");
    obj = amxd_dm_signal_get_object(dm, event_data);
    when_null_trace(obj, exit, ERROR, "Unable to get the modified pool object.");
    enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}

/**
 * @brief
 * Event handler function when the Interface field of the pool change.
 *
 * @param event_name Name of the event send to the object, not used.
 * @param event_data data from the called event.
 * @param priv Additionnal arguments, not used.
 */
void _dhcpv6s_interface_changed(UNUSED const char* const event_name,
                                const amxc_var_t* const event_data,
                                UNUSED void* const priv) {
    amxd_status_t status = amxd_status_unknown_error;
    bool enable = false;
    amxd_dm_t* dm = NULL;
    amxd_object_t* obj = NULL;

    SAH_TRACEZ_INFO(ME, "In interface_changed event handler function.");

    dm = dhcp6_get_dm();
    when_null_trace(dm, exit, ERROR, "Cannot get DHCPv6 data model.");
    obj = amxd_dm_signal_get_object(dm, event_data);
    when_null_trace(obj, exit, ERROR, "Cannot get pool object.");

    status = disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to disable pool.");
    enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}

/**
 * @brief
 * Handler event when a new pool is added to the DHCPv6.Server data model.
 *
 * @param event_name Name of the event send to the object, not used.
 * @param event_data data from the called event.
 * @param priv Additionnal arguments, not used.
 */
void _dhcpv6s_pool_added(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {
    amxd_status_t status = amxd_status_unknown_error;
    bool enable = false;
    amxd_dm_t* dm = NULL;
    amxd_object_t* templ = NULL;
    amxd_object_t* obj = NULL;
    const char* name = NULL;

    SAH_TRACEZ_INFO(ME, "In pool_added event handler function.");

    name = GET_CHAR(event_data, "name");
    when_null_trace(name, exit, ERROR, "Cannot get object name.");

    dm = dhcp6_get_dm();
    when_null_trace(dm, exit, ERROR, "Cannot get DHCPv6 data model.");
    templ = amxd_dm_signal_get_object(dm, event_data);
    when_null_trace(templ, exit, ERROR, "Cannot get template for pool object.");
    obj = amxd_object_get_instance(templ, name, 0);
    when_null_trace(obj, exit, ERROR, "Cannot get pool object.");

    enable = amxd_object_get_value(bool, obj, "Enable", NULL);
    status = enable ? enable_pool(obj) : disable_pool(obj);
    when_failed_trace(status, exit, ERROR, "Unable to enable or disable pool.");
exit:
    return;
}