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

#include <stdlib.h>

#include "dhcp6_dm_mngr.h"
#include "firewall.h"

#define ME "dmmngr"

char* dm_mngr_get_interface_alias(const char* interface) {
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

uint32_t dm_mngr_pool_interface_matches(const char* interface) {
    uint32_t result = 0;
    amxc_llist_t matches;
    amxc_llist_init(&matches);

    amxd_object_t* pools = amxd_dm_findf(dhcp6_get_dm(), "DHCPv6.Server.Pool.");
    amxd_object_resolve_pathf(pools, &matches, ".[Interface=='%s'].*", interface);
    result = amxc_llist_size(&matches);
    amxc_llist_clean(&matches, amxc_string_list_it_free);
    return result;
}

void dm_mngr_pool_enable_action_cb(amxd_object_t* object, bool enable) {
    amxd_object_enable_action_cb(object, action_object_add_inst, _dhcp6_add_pool, enable);
    amxd_object_enable_action_cb(object, action_object_del_inst, _dhcp6_remove_pool, enable);
    amxd_object_enable_action_cb(object, action_object_write, _dhcp6_update_pool, enable);
}

int dm_mngr_add_pool(UNUSED const char* func_name,
                     amxc_var_t* args,
                     amxc_var_t* ret) {
    int retval = -1;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* pool = amxd_dm_findf(dm, "DHCPv6.Server.Pool");
    amxd_object_t* inst = NULL;
    amxc_var_t* parameters = NULL;
    amxc_var_t* alias_v = NULL;
    const char* interface = NULL;
    char* alias = NULL;

    when_null(pool, exit);

    parameters = GET_ARG(args, PARAMS);
    when_null(parameters, exit);

    interface = GET_CHAR(parameters, "Interface");
    alias_v = GET_ARG(parameters, "Alias");
    alias = amxc_var_dyncast(cstring_t, alias_v);
    amxc_var_delete(&alias_v);

    dm_mngr_pool_enable_action_cb(pool, false);

    inst = amxd_object_findf(pool, ".%s", alias);

    if(inst == NULL) {
        retval = dm_mngr_create(pool, alias, parameters, ret);
    } else {
        retval = dm_mngr_update(inst, parameters);
    }

    if((retval == 0) && (interface != NULL) && (*interface != 0)) {
        uint32_t max = dm_mngr_pool_interface_matches(interface);
        char* tr181_alias = dm_mngr_get_interface_alias(interface);
        if(tr181_alias != NULL) {
            firewall_open_dhcp_port(tr181_alias,
                                    interface,
                                    max);
        } else {
            amxd_trans_t trans;
            amxd_trans_init(&trans);
            amxd_trans_select_object(&trans, pool);
            amxd_trans_select_pathf(&trans, ".%s.", alias);
            amxd_trans_set_value(cstring_t, &trans, "Interface", "");
            amxd_trans_apply(&trans, dhcp6_get_dm());
            amxd_trans_clean(&trans);
            retval = -1;
        }
        free(tr181_alias);
    }

    dm_mngr_pool_enable_action_cb(pool, true);

exit:
    free(alias);
    return retval;
}

int dm_mngr_remove_pool(UNUSED const char* func_name,
                        amxc_var_t* args,
                        UNUSED amxc_var_t* ret) {
    int retval = -1;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* pool = amxd_dm_findf(dm, "DHCPv6.Server.Pool.");
    amxc_var_t* params = GET_ARG(args, PARAMS);
    const char* alias = GET_CHAR(params, "Alias");

    when_null(pool, exit);

    dm_mngr_pool_enable_action_cb(pool, false);

    retval = dm_mngr_remove(pool, alias);

    dm_mngr_pool_enable_action_cb(pool, true);

exit:
    return retval;
}
