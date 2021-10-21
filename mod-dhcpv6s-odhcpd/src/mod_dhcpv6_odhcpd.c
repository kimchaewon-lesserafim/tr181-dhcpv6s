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

#include "mod_dhcpv6_odhcpd.h"

#define ODHCPD_DEFAULT_TIMER    20000

#define ME "odhcpd"

static amxp_timer_t* odhcpd_timer;

static void odhcpd_fill_validtime(amxc_var_t* lease, amxc_var_t* valid) {
    if((lease != NULL) && (valid != NULL)) {
        amxc_var_set(int32_t, GET_ARG(lease, "preferred-lifetime"), amxc_var_constcast(int32_t, valid));
        amxc_var_set(int32_t, GET_ARG(lease, "valid-lifetime"), amxc_var_constcast(int32_t, valid));
    }
}

void odhcpd_poll_leases(UNUSED amxp_timer_t* timer,
                        UNUSED void* priv) {
    int status = -1;
    amxc_var_t ret;
    amxc_var_t output;
    amxc_var_init(&ret);
    amxc_var_init(&output);
    amxc_var_set_type(&output, AMXC_VAR_ID_HTABLE);
    amxb_bus_ctx_t* ctx = amxb_be_who_has("dhcp.");

    when_failed(amxb_call(ctx, "dhcp.", "ipv6leases", NULL, &ret, 3), exit);
    amxc_var_for_each(var, GETP_ARG(&ret, "0.device")) {
        //real interface, needs conversion to tr181-ip alias
        const char* name = NULL;
        amxc_string_t path;
        amxc_var_t tmp;
        amxc_string_init(&path, 0);
        amxc_var_init(&tmp);
        const char* r_iface = amxc_var_key(var);
        amxc_var_t* leases = GET_ARG(var, "leases");

        amxc_string_setf(&path, "IP.Interface.[Name=='%s'].Alias", r_iface);
        if(amxb_get(ctx, amxc_string_get(&path, 0), 0, &tmp, 3) == AMXB_STATUS_OK) {
            name = GET_CHAR(amxc_var_get_first(GET_ARG(&tmp, "0")), "Alias");
        } else {
            SAH_TRACEZ_ERROR(ME, "Could not resolve iface alias");
        }
        if((name != NULL) && (leases != NULL)) {
            amxc_var_t clients;
            amxc_var_init(&clients);
            amxc_var_set_type(&clients, AMXC_VAR_ID_HTABLE);
            amxc_var_for_each(lease, leases) {
                const char* duid = GET_CHAR(lease, "duid");
                amxc_var_t* ipv6addr = GET_ARG(lease, "ipv6-addr");
                amxc_var_t* valid = GET_ARG(lease, "valid");
                if(ipv6addr == NULL) {
                    ipv6addr = GET_ARG(lease, "ipv6-prefix");
                }
                if((duid != NULL) && (ipv6addr != NULL)) {
                    amxc_var_t* lease_list = GET_ARG(&clients, duid);
                    if(lease_list == NULL) {
                        amxc_var_t* list = amxc_var_add_key(amxc_llist_t,
                                                            &clients,
                                                            duid,
                                                            amxc_var_constcast(amxc_llist_t, ipv6addr));
                        amxc_var_for_each(elem, list) {
                            odhcpd_fill_validtime(elem, valid);
                        }
                    } else {
                        amxc_var_for_each(ipv6, ipv6addr) {
                            amxc_var_t* entry = amxc_var_add(amxc_htable_t,
                                                             lease_list,
                                                             amxc_var_constcast(amxc_htable_t, ipv6));
                            odhcpd_fill_validtime(entry, valid);
                        }
                    }
                }
            }
            amxc_var_add_key(amxc_htable_t,
                             &output,
                             name,
                             amxc_var_constcast(amxc_htable_t, &clients));
            amxc_var_clean(&clients);
        }
        amxc_var_clean(&tmp);
        amxc_string_clean(&path);

    }
    amxc_var_clean(&ret);

    if(amxc_var_get_first(&output) != NULL) {
        when_failed(amxm_execute_function("self",
                                          MOD_DM_MNGR,
                                          "update-leases",
                                          &output,
                                          &ret), exit);
    }

    status = 0;
exit:
    if(status != 0) {
        SAH_TRACEZ_ERROR(ME, "error polling odhcpd ipv6leases");
    }
    amxc_var_clean(&ret);
    amxc_var_clean(&output);
    amxp_timer_start(odhcpd_timer, ODHCPD_DEFAULT_TIMER);
}

static AMXM_CONSTRUCTOR dhcpv6_odhcpd_start(void) {
    amxp_timer_new(&odhcpd_timer, odhcpd_poll_leases, NULL);
    amxp_timer_start(odhcpd_timer, 3000);
    return 0;
}

static AMXM_DESTRUCTOR dhcpv6_odhcpd_stop(void) {
    amxp_timer_delete(&odhcpd_timer);

    return 0;
}
