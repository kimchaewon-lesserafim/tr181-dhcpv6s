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
#include <string.h>
#include <stdlib.h>

#include "dm_dhcp6.h"
#include "firewall.h"

#define ME "dm"

amxd_status_t _check_is_empty_or_in(amxd_object_t* object,
                                    amxd_param_t* param,
                                    amxd_action_t reason,
                                    const amxc_var_t* const args,
                                    amxc_var_t* const retval,
                                    void* priv) {
    amxd_status_t status = amxd_status_unknown_error;

    status = amxd_action_param_check_is_in(object, param, reason,
                                           args, retval, priv);

    if(status != amxd_status_ok) {
        char* input = amxc_var_dyncast(cstring_t, args);
        if((input == NULL) || (*input == 0)) {
            status = amxd_status_ok;
        }
        free(input);
    }
    return status;
}

static bool dhcp6_pool_object_is_changed(amxd_object_t* object, amxc_var_t* new_values) {
    int result = 0;
    bool retval = false;

    amxc_var_for_each(value, new_values) {
        const char* param_name = amxc_var_key(value);
        const amxc_var_t* param_value = amxd_object_get_param_value(object, param_name);
        if(amxc_var_compare(value, param_value, &result) == 0) {
            if(result != 0) {
                retval = true;
                break;
            }
        }
    }

    return retval;
}

static char* dhcp6_get_interface_alias(const char* interface) {
    amxc_var_t ret;
    amxc_var_init(&ret);
    amxc_string_t path;
    amxc_string_init(&path, 0);
    amxc_string_setf(&path, "%sAlias", interface);
    amxb_bus_ctx_t* ctx = amxb_be_who_has("IP.");
    char* if_alias = NULL;
    if(amxb_get(ctx, amxc_string_get(&path, 0), 0, &ret, 3) == AMXB_STATUS_OK) {
        if_alias = amxc_var_dyncast(cstring_t, GET_ARG(amxc_var_get_first(GET_ARG(&ret, "0")), "Alias"));
    }
    amxc_string_clean(&path);
    amxc_var_clean(&ret);

    return if_alias;
}

static int dhcp6_build_pool_data(amxd_object_t* pool, const amxc_var_t* event_data, bool remove) {
    const char* pool_status = NULL;
    int status = -1;
    amxc_var_t* params = NULL;
    char* alias = NULL;
    char* ptr = NULL;
    char* interface = NULL;
    char* iface_alias = NULL;
    amxd_object_t* server = amxd_dm_findf(dhcp6_get_dm(), "DHCPv6.Server.");
    bool server_enable = amxd_object_get_value(bool, server, "Enable", NULL);
    bool enable = amxd_object_get_value(bool, pool, "Enable", NULL);
    amxc_var_t ret;
    amxc_var_t data;
    amxc_var_init(&ret);
    amxc_var_init(&data);

    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    if(event_data == NULL) {
        params = amxc_var_add_key(amxc_htable_t, &data, PARAMS, NULL);
        amxd_object_get_params(pool, params, amxd_dm_access_protected);
    } else {
        params = GET_ARG(event_data, "parameters");
    }

    interface = amxc_var_dyncast(cstring_t, GET_ARG(params, "Interface"));
    alias = amxc_var_dyncast(cstring_t, GET_ARG(params, "Alias"));

    when_null(alias, exit);

    ptr = strstr(alias, "-");
    if(ptr != NULL) {
        *ptr = '_';
        while((ptr = strstr(ptr, "-"))) {
            *ptr = '_';
        }
        amxc_var_add_key(cstring_t, params, "dhcpv6s181alias", GET_CHAR(params, "Alias"));
        amxc_var_set(cstring_t, GET_ARG(params, "Alias"), alias);
    }

    if(!remove) {
        if((interface != NULL) && (*interface != 0)) {
            iface_alias = dhcp6_get_interface_alias(interface);
        }

        if(iface_alias == NULL) {
            amxd_object_set_value(cstring_t, pool, "Interface", "");
            goto exit;
        } else {
            amxc_var_set(cstring_t, GET_ARG(params, "Interface"), iface_alias);
        }

        firewall_open_dhcp_port(iface_alias, interface);
    } else {
        firewall_close_dhcp_port(interface);
    }

    status = amxm_execute_function(GET_CHAR(params, "Controller"),
                                   MOD_DHCPV6S_UCI,
                                   remove ? "remove-pool" : "update-pool",
                                   &data,
                                   &ret);

exit:
    if(!remove) {
        if(status != 0) {
            pool_status = "Error_Misconfigured";
        } else if(server_enable) {
            if(enable) {
                pool_status = "Enabled";
            } else {
                pool_status = "Disabled";
            }
        } else {
            pool_status = "Disabled";
        }
        amxd_object_set_value(cstring_t, pool, "Status", pool_status);
    }

    free(interface);
    free(alias);
    free(iface_alias);
    amxc_var_clean(&ret);
    amxc_var_clean(&data);
    return status;
}

void _dhcp6_server_pool_added(UNUSED const char* const event_name,
                              const amxc_var_t* const event_data,
                              UNUSED void* const priv) {
    amxd_object_t* obj = NULL;
    uint32_t index = GET_UINT32(event_data, "index");
    const char* path = GET_CHAR(event_data, "path");
    obj = amxd_dm_findf(dhcp6_get_dm(), "%s.%d", path, index);

    dhcp6_build_pool_data(obj, event_data, false);
}

amxd_status_t _dhcp6_add_pool(amxd_object_t* object,
                              amxd_param_t* param,
                              amxd_action_t reason,
                              const amxc_var_t* const args,
                              amxc_var_t* const retval,
                              void* priv) {
    amxd_status_t status = amxd_status_ok;

    status = amxd_action_object_add_inst(object, param, reason, args, retval, priv);

    /**
     * Workaround: default loading don't provide all the parameters,
     * so have to rely on dm:instance-added event for now.
     * add-inst wrapper used just to be able to disable the action handlers for now.
     *
     * dhcp6_build_pool_data(instance, NULL, false);
     */

    return status;
}

amxd_status_t _dhcp6_update_pool(UNUSED amxd_object_t* object,
                                 amxd_param_t* param,
                                 UNUSED amxd_action_t reason,
                                 const amxc_var_t* const args,
                                 UNUSED amxc_var_t* const retval,
                                 UNUSED void* priv) {
    amxd_status_t status = amxd_status_ok;
    amxd_object_t* instance = NULL;

    when_false(dhcp6_pool_object_is_changed(object, GET_ARG(args, "parameters")), exit);
    status = amxd_action_object_write(object, param, reason, args, retval, priv);
    when_failed(status, exit);
    when_true(amxd_object_get_type(object) != amxd_object_instance, exit);

    dhcp6_build_pool_data(instance, NULL, false);

exit:
    return status;
}

amxd_status_t _dhcp6_remove_pool(UNUSED amxd_object_t* object,
                                 UNUSED amxd_param_t* param,
                                 UNUSED amxd_action_t reason,
                                 UNUSED const amxc_var_t* const args,
                                 UNUSED amxc_var_t* const retval,
                                 UNUSED void* priv) {
    amxd_status_t status = amxd_status_ok;
    amxd_object_t* instance = NULL;
    amxc_var_t ret;
    uint32_t index = GET_UINT32(args, "index");
    char* name = amxc_var_dyncast(cstring_t, GET_ARG(args, "name"));

    amxc_var_init(&ret);

    status = amxd_action_object_del_inst(object, param, reason, args, retval, priv);
    when_failed(status, exit);
    instance = amxd_object_get_instance(object, name, index);

    dhcp6_build_pool_data(instance, NULL, true);

exit:
    return status;
}
