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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "mod_dhcpv6_uci.h"
#include "ubus_uci.h"

#define ME "dhcpv6s_uci"

enum DHCP6_UCI_PARAMS {
    DHCP6_INTERFACE,
    DNS_SERVERS,
    NTP_SERVERS,
    DHCP6_END
};

struct dhcp6_param_translation {
    const char* uci;
    const char* tr181;
} tr181_translation[] = {
    { "interface", "Interface"},   /* DHCP6_INTERFACE */
    { "dns", "DNS"},               /* local DNS_SERVERS */
    { "ntp", "NTP"}                /* local NTP_SERVERS */
};

struct _mod_dhcpv6_uci {
    amxm_shared_object_t* so;
};

static struct _mod_dhcpv6_uci uci;

/**
 * @brief
 * Translate the DHCPv6 pool parameters to uci configuration.
 *
 * @param orig DHCPv6 pool parameters
 * @param dest uci configuration to fill .
 */
static void translate_tr181_to_uci(amxc_var_t* orig, amxc_var_t* dest) {
    const char* tr181_alias = NULL;
    amxc_var_t* tmp_list = NULL;
    const char* tmp = NULL;

    when_null_trace(orig, exit, ERROR, "Unable to get DHCPv6 pool parameters.");
    when_null_trace(dest, exit, ERROR, "Return variant not initialised.");

    tr181_alias = GET_CHAR(orig, "dhcpv6s181alias");
    if((tr181_alias != NULL) && (*tr181_alias != '\0')) {
        amxc_var_add_key(cstring_t, dest, "dhcpv6s181alias", GET_CHAR(orig, "dhcpv6s181alias"));
    }

    amxc_var_add_key(cstring_t, dest, "dhcpv6", "server");
    amxc_var_add_key(bool, dest, "dns_service", 1);

    tmp = GET_CHAR(orig, tr181_translation[DHCP6_INTERFACE].tr181);
    if((tmp != NULL) && (*tmp != '\0')) {
        amxc_var_add_key(cstring_t, dest, tr181_translation[DHCP6_INTERFACE].uci, tr181_alias); // uci can't handle tr181 interface paths
    }

    tmp_list = GET_ARG(orig, tr181_translation[DNS_SERVERS].tr181);
    if(tmp_list != NULL) {
        amxc_var_add_key(amxc_llist_t, dest, tr181_translation[DNS_SERVERS].uci, amxc_var_constcast(amxc_llist_t, tmp_list));
    }

    tmp_list = GET_ARG(orig, tr181_translation[NTP_SERVERS].tr181);
    if(tmp_list != NULL) {
        amxc_var_add_key(amxc_llist_t, dest, tr181_translation[NTP_SERVERS].uci, amxc_var_constcast(amxc_llist_t, tmp_list));
    }
exit:
    return;
}

/**
 * @brief
 * Enable DHCPv6 pool in the uci config.
 * It also enable DNS and NTP servers configuration as no DHCP option can be passed.
 *
 * @param function_name Name of the function called.
 * @param args Parameters from the amxd pool object.
 * @param ret Return variant.
 * @return int 0 on success.
 */
static int uci_enable_pool(UNUSED const char* function_name,
                           amxc_var_t* args,
                           amxc_var_t* ret) {
    int retval = 1;
    amxc_var_t uci_args;
    amxc_var_t* params = NULL;
    const char* alias = NULL;

    amxc_var_init(&uci_args);
    amxc_var_set_type(&uci_args, AMXC_VAR_ID_HTABLE);

    params = GET_ARG(args, PARAMS);
    when_null_trace(params, exit, ERROR, "Unable to get pool parameters.");
    alias = GET_CHAR(params, "Alias");
    when_null_trace(alias, exit, ERROR, "Unable to get Alias.");

    translate_tr181_to_uci(params, &uci_args);

    retval = uci_call("set", "dhcp", alias, "dhcp", &uci_args, ret);
    if(retval != 0) {
        retval = uci_call("add", "dhcp", alias, "dhcp", &uci_args, ret);
        when_failed_trace(retval, exit, ERROR, "Unable to set dhcp entry in uci.");
    }

    retval = uci_call("commit", "dhcp", NULL, NULL, NULL, ret);
    when_failed_trace(retval, exit, ERROR, "Unable to commit change to uci.");
exit:
    amxc_var_clean(ret);
    amxc_var_clean(params);
    amxc_var_clean(&uci_args);
    return retval;
}

/**
 * @brief
 * Disable DHCPv6 pool in the uci config.
 * It also disable DNS and NTP server configuration.
 *
 * @param function_name Name of the function called.
 * @param args Parameters from the amxd pool object.
 * @param ret Return variant.
 * @return int 0 on success.
 */
static int uci_disable_pool(UNUSED const char* function_name,
                            amxc_var_t* args,
                            amxc_var_t* ret) {
    int retval = 1;
    amxc_var_t uci_args;
    amxc_var_t empty_list;
    amxc_var_t* params = NULL;
    const char* alias = NULL;

    amxc_var_init(&uci_args);
    amxc_var_set_type(&uci_args, AMXC_VAR_ID_HTABLE);
    amxc_var_init(&empty_list);
    amxc_var_set_type(&empty_list, AMXC_VAR_ID_LIST);

    params = GET_ARG(args, PARAMS);
    when_null_trace(params, exit, ERROR, "Unable to get pool parameters.");
    alias = GET_CHAR(params, "Alias");
    when_null_trace(alias, exit, ERROR, "Unable to get Alias.");

    amxc_var_add_key(cstring_t, &uci_args, "dhcpv6", "disabled");
    amxc_var_add_key(bool, &uci_args, "dns_service", 0);
    retval = uci_call("set", "dhcp", alias, "dhcp", &uci_args, ret);
    when_failed_trace(retval, exit, ERROR, "Unable to set dhcpv6 to disable.");
    retval = uci_call("commit", "dhcp", NULL, NULL, NULL, ret);
    when_failed_trace(retval, exit, ERROR, "Unable to commit change to uci.");
exit:
    amxc_var_clean(&uci_args);
    amxc_var_clean(&empty_list);
    return retval;
}

/**
 * @brief
 * Start and register functions for the uci module.
 *
 * @return AMXM_CONSTRUCTOR always return 0.
 */
static AMXM_CONSTRUCTOR dhcpv6_uci_start(void) {
    amxm_module_t* mod = NULL;

    uci.so = amxm_so_get_current();

    amxm_module_register(&mod, uci.so, MOD_DHCPV6S_UCI);
    amxm_module_add_function(mod, "enable-pool", uci_enable_pool);
    amxm_module_add_function(mod, "disable-pool", uci_disable_pool);

    return 0;
}

/**
 * @brief
 * Stop and clean the uci module.
 *
 * @return AMXM_DESTRUCTOR always return 0.
 */
static AMXM_DESTRUCTOR dhcpv6_uci_stop(void) {
    uci.so = NULL;
    return 0;
}
