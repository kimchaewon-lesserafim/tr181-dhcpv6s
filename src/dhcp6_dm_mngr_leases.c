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
#include <string.h>

#include "dhcp6_dm_mngr.h"
#include "dm_dhcp6.h"
#include "dhcp6_server_info.h"

#define GET_FIRST_STRING_LIST(list) \
    amxc_string_get(amxc_string_from_llist_it(amxc_llist_get_first(list)), 0)

/**
 * @brief
 * Add a lease to the client data model.
 *
 * @param lease The lease to add.
 * @param client The client to add the lease to.
 */
static void dm_add_lease(amxc_var_t* lease,
                         amxd_object_t* client) {
    amxc_string_t prefix_str;
    amxd_trans_t trans;
    const char* ipv6;
    bool prefix = false;
    uint32_t prefix_len;
    amxc_ts_t* validt = NULL;
    amxc_ts_t* preferredt = NULL;

    amxc_string_init(&prefix_str, 0);
    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    when_null_trace(lease, exit, ERROR, "no lease given to add.");
    when_null_trace(client, exit, ERROR, "No client given to add the lease to.");

    ipv6 = GETP_CHAR(lease, "address");
    prefix_len = GET_UINT32(lease, "prefix-length");
    validt = amxc_var_dyncast(amxc_ts_t, GET_ARG(lease, "valid-lifetime"));
    preferredt = amxc_var_dyncast(amxc_ts_t, GET_ARG(lease, "preferred-lifetime"));

    prefix = (prefix_len > 0 && prefix_len < 128);

    if(prefix) {
        amxc_string_setf(&prefix_str, "%s/%d", ipv6, prefix_len);
        ipv6 = amxc_string_get(&prefix_str, 0);
    } else {
        ipv6 = GETP_CHAR(lease, "address");
    }

    amxd_trans_select_object(&trans, client);
    amxd_trans_select_pathf(&trans, prefix ? ".IPv6Prefix." : ".IPv6Address.");
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(cstring_t, &trans, prefix ? "Prefix" : "IPAddress", ipv6);

    amxd_trans_set_value(amxc_ts_t, &trans, "PreferredLifetime", preferredt);
    amxd_trans_set_value(amxc_ts_t, &trans, "ValidLifetime", validt);
    amxd_trans_apply(&trans, dhcp6_get_dm());

exit:
    free(validt);
    free(preferredt);
    amxd_trans_clean(&trans);
    amxc_string_clean(&prefix_str);
    return;
}

/**
 * @brief
 * Add a client to the pool data model.
 *
 * @param client The client object to add.
 * @param pool The pool to add the client to.
 */
static void dm_add_client(amxc_var_t* client, amxd_object_t* pool) {
    amxd_trans_t trans;
    amxc_llist_t cli_inst;
    amxd_object_t* client_obj = NULL;
    amxc_var_t* leases = NULL;
    const char* path = NULL;
    const char* duid = NULL;
    int retval = 0;

    amxc_llist_init(&cli_inst);
    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    when_null_trace(client, exit, ERROR, "Cannot add null client to pool.");
    when_null_trace(pool, exit, ERROR, "cannot add client to null pool.");

    duid = amxc_var_key(client);
    when_null_trace(duid, exit, ERROR, "No DUID given to the client by dhcpv6 server.");

    amxd_trans_select_object(&trans, pool);
    amxd_trans_select_pathf(&trans, ".Client.");
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(cstring_t, &trans, "DUID", duid);
    retval = amxd_trans_apply(&trans, dhcp6_get_dm());
    when_failed_trace(retval, exit, ERROR, "Unable to add client instance with duid %s.", duid);

    amxd_object_resolve_pathf(pool, &cli_inst, ".Client.[DUID=='%s'].", duid);
    when_false_trace(amxc_llist_size(&cli_inst) == 1, exit, ERROR, "Unable to get back client.");
    path = GET_FIRST_STRING_LIST(&cli_inst);
    client_obj = amxd_dm_findf(dhcp6_get_dm(), "%s", path);

    leases = GET_ARG(client, "ipv6-addr");
    if(leases != NULL) {
        amxc_var_for_each(lease, leases) {
            dm_add_lease(lease, client_obj);
        }
    } else {
        SAH_TRACEZ_INFO(ME, "No ipv6 address given.");
    }

    leases = GET_ARG(client, "ipv6-prefix");
    if(leases != NULL) {
        amxc_var_for_each(lease, leases) {
            dm_add_lease(lease, client_obj);
        }
    } else {
        SAH_TRACEZ_INFO(ME, "No ipv6 prefix given.");
    }

exit:
    amxc_llist_clean(&cli_inst, amxc_string_list_it_free);
    amxd_trans_clean(&trans);
    return;
}

/**
 * @brief
 * Remove a client from the dhcpv6 pool data model.
 *
 * @param templ Template object.
 * @param client Client to delete.
 * @param priv Client's pool private data.
 * @return int 0 always.
 */
static int dm_remove_client(UNUSED amxd_object_t* templ,
                            amxd_object_t* client,
                            UNUSED void* priv) {
    when_null_trace(client, exit, WARNING, "Client to suppress is null.");
    amxd_object_emit_del_inst(client);
    amxd_object_delete(&client);
exit:
    return 0;
}

/**
 * @brief
 * Add leases to the correct pool server. Remove all lease before.
 *
 * @param function_name Name of the function called.
 * @param args Leases to add.
 * @param ret The return variant.
 */
int dm_mngr_set_leases(UNUSED const char* function_name,
                       amxc_var_t* args,
                       UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    amxd_object_t* pools = amxd_dm_findf(dhcp6_get_dm(), "DHCPv6.Server.Pool.");

    SAH_TRACEZ_INFO(ME, "In set leases.");

    when_null_trace(args, exit, ERROR, "Unable get to data from call.");

    amxd_object_for_each(instance, it, pools) {
        amxd_object_t* pool = amxc_container_of(it, amxd_object_t, it);
        server_info_t* info = (server_info_t*) pool->priv;
        if((info != NULL) && (info->intf_name != NULL) && (strncmp(info->intf_name, amxc_var_key(amxc_var_get_first(args)), strlen(info->intf_name)) == 0)) {
            amxd_object_for_all(info->obj, ".Client.*", dm_remove_client, info);
            amxc_var_for_each(client, amxc_var_get_first(args)) {
                dm_add_client(client, info->obj);
            }
        }
    }
    status = amxd_status_ok;
exit:
    return status;
}