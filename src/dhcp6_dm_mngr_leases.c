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

#include <debug/sahtrace.h>

#include "dhcp6_dm_mngr.h"

#define GET_FIRST_STRING_LIST(list) \
    amxc_string_get(amxc_string_from_llist_it(amxc_llist_get_first(list)), 0)

#define ME "dmmngr"

static void dm_remove_leases(amxd_object_t* client, amxc_var_t* leases) {
    amxc_llist_t paths;
    amxc_llist_init(&paths);

    amxd_object_resolve_pathf(client, &paths, ".IPv6Address.*");
    amxc_llist_for_each(it, (&paths)) {
        bool found = false;
        const char* path = amxc_string_get(amxc_string_from_llist_it(it), 0);
        amxd_object_t* obj = amxd_dm_findf(dhcp6_get_dm(), "%s", path);
        char* ipv6 = amxd_object_get_value(cstring_t, obj, "IPAddress", NULL);
        if(ipv6 != NULL) {
            amxc_var_for_each(lease, leases) {
                if(GET_ARG(lease, "prefix-length") != NULL) {
                    continue;
                }
                const char* lease_ipv6 = GET_CHAR(lease, "address");
                if((lease_ipv6 != NULL) && (strcmp(lease_ipv6, ipv6) == 0)) {
                    found = true;
                    break;
                }
            }
            if(!found) {
                amxd_object_emit_del_inst(obj);
                amxd_object_delete(&obj);
            }
        }
        free(ipv6);
    }

    amxc_llist_clean(&paths, amxc_string_list_it_free);
    amxd_object_resolve_pathf(client, &paths, ".IPv6Prefix.*");
    amxc_llist_for_each(it, (&paths)) {
        bool found = false;
        const char* path = amxc_string_get(amxc_string_from_llist_it(it), 0);
        amxd_object_t* obj = amxd_dm_findf(dhcp6_get_dm(), "%s", path);
        char* ipv6 = amxd_object_get_value(cstring_t, obj, "Prefix", NULL);
        if(ipv6 != NULL) {
            amxc_var_for_each(lease, leases) {
                if(GET_ARG(lease, "prefix-length") == NULL) {
                    continue;
                }
                const char* lease_ipv6 = GET_CHAR(lease, "address");
                if((lease_ipv6 != NULL) && (strstr(ipv6, lease_ipv6) != NULL)) {
                    found = true;
                    break;
                }
            }
            if(!found) {
                amxd_object_emit_del_inst(obj);
                amxd_object_delete(&obj);
            }
        }
        free(ipv6);
    }

    amxc_llist_clean(&paths, amxc_string_list_it_free);
}

static void dm_calculate_time(amxc_ts_t* time, int32_t seconds) {
    if(seconds > 0) {
        amxc_ts_now(time);
        time->sec += seconds;
    } else {
        const char* str_exp = "9999-12-31T23:59:59Z";
        amxc_ts_parse(time, str_exp, strlen(str_exp));
    }
}

static void dm_update_leases(amxd_object_t* client,
                             amxc_var_t* lease) {
    amxc_string_t prefix_str;
    amxc_string_init(&prefix_str, 0);
    amxc_llist_t matches;
    amxc_llist_init(&matches);
    amxd_trans_t trans;
    amxd_trans_init(&trans);
    amxc_ts_t validt;
    amxc_ts_t preferredt;
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    const char* ipv6 = GETP_CHAR(lease, "address");
    uint32_t prefix_len = GET_UINT32(lease, "prefix-length");
    int32_t valids = GET_INT32(lease, "valid-lifetime");
    int32_t preferreds = GET_INT32(lease, "preferred-lifetime");
    bool prefix = (prefix_len > 0 && prefix_len < 128);
    if(prefix) {
        amxc_string_setf(&prefix_str, "%s/%d", ipv6, prefix_len);
        ipv6 = amxc_string_get(&prefix_str, 0);
    } else {
        ipv6 = GETP_CHAR(lease, "address");
    }

    amxd_object_resolve_pathf(client,
                              &matches,
                              prefix ? ".IPv6Prefix.[Prefix=='%s']" : ".IPv6Address.[IPAddress=='%s']",
                              ipv6);

    if(amxc_llist_size(&matches) != 0) {
        amxd_trans_select_pathf(&trans,
                                "%s",
                                GET_FIRST_STRING_LIST(&matches));
    } else {
        amxd_trans_select_object(&trans, client);
        amxd_trans_select_pathf(&trans, prefix ? ".IPv6Prefix" : ".IPv6Address.");
        amxd_trans_add_inst(&trans, 0, NULL);
        amxd_trans_set_value(cstring_t, &trans, prefix ? "Prefix" : "IPAddress", ipv6);
    }

    dm_calculate_time(&validt, valids);
    dm_calculate_time(&preferredt, preferreds);
    amxd_trans_set_value(amxc_ts_t, &trans, "PreferredLifetime", &preferredt);
    amxd_trans_set_value(amxc_ts_t, &trans, "ValidLifetime", &validt);
    amxd_trans_apply(&trans, dhcp6_get_dm());

    amxd_trans_clean(&trans);
    amxc_llist_clean(&matches, amxc_string_list_it_free);
    amxc_string_clean(&prefix_str);
}

static int dm_remove_clients(UNUSED amxd_object_t* templ,
                             amxd_object_t* client,
                             void* priv) {
    amxc_var_t* clients = (amxc_var_t*) priv;
    char* duid = amxd_object_get_value(cstring_t, client, "DUID", NULL);
    if(GET_ARG(clients, duid) == NULL) {
        amxd_object_emit_del_inst(client);
        amxd_object_delete(&client);
    }
    return 0;
}

static int dm_update_clients(UNUSED amxd_object_t* templ,
                             amxd_object_t* instance,
                             void* priv) {
    char* alias = amxd_object_get_value(cstring_t, instance, "Alias", NULL);
    amxc_var_t* clients = GET_ARG((amxc_var_t*) priv, alias);
    when_null(clients, exit);
    amxd_object_for_all(instance, ".Client.*", dm_remove_clients, clients);
    amxc_var_for_each(client, clients) {
        int retval = 0;
        const char* duid = amxc_var_key(client);
        amxd_object_t* client_obj = NULL;
        amxc_llist_t cli_inst;
        amxc_llist_init(&cli_inst);
        amxd_object_resolve_pathf(instance, &cli_inst, ".Client.[DUID=='%s']", duid);
        if(amxc_llist_size(&cli_inst) != 0) {
            const char* path = GET_FIRST_STRING_LIST(&cli_inst);
            client_obj = amxd_dm_findf(dhcp6_get_dm(), "%s", path);
        }
        if(client_obj == NULL) {
            amxd_trans_t trans;
            amxd_trans_init(&trans);
            amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
            amxd_trans_select_object(&trans, instance);
            amxd_trans_select_pathf(&trans, ".Client.");
            amxd_trans_add_inst(&trans, 0, NULL);
            amxd_trans_set_value(cstring_t, &trans, "DUID", duid);
            amxd_trans_apply(&trans, dhcp6_get_dm());
            retval = amxd_trans_apply(&trans, dhcp6_get_dm());
            amxd_trans_clean(&trans);
            if(retval != amxd_status_ok) {
                SAH_TRACEZ_ERROR(ME, "Problem creating client with DUID: %s", duid);
            } else {
                amxd_object_resolve_pathf(instance, &cli_inst, ".Client.[DUID=='%s'].", duid);
                if(amxc_llist_size(&cli_inst) != 0) {
                    const char* path = GET_FIRST_STRING_LIST(&cli_inst);
                    client_obj = amxd_dm_findf(dhcp6_get_dm(), "%s", path);
                }
            }
        }
        if(client_obj != NULL) {
            dm_remove_leases(client_obj, client);
            amxc_var_for_each(entry, client) {
                const char* ipv6 = GET_CHAR(entry, "address");
                if(ipv6 != NULL) {
                    dm_update_leases(client_obj, entry);
                }
            }
        }
        amxc_llist_clean(&cli_inst, amxc_string_list_it_free);
    }
exit:
    free(alias);
    return 0;
}

int dm_mngr_update_leases(UNUSED const char* func_name,
                          amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_object_t* pools = amxd_dm_findf(dm, "DHCPv6.Server.Pool.");

    amxd_object_for_all(pools, ".*", dm_update_clients, args);

    return 0;
}
