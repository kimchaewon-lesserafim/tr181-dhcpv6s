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

#include "mod_dhcpv6_uci.h"
#include "ubus_uci.h"

#define ME "dhcpv6s_uci"

enum DHCP6_UCI_PARAMS {
    DHCP6_INTERFACE,
    DHCP6_END
};

struct dhcp6_param_translation {
    const char* uci;
    const char* tr181;
} tr181_translation[] = {
    { "interface", "Interface" }    /* DHCP6_INTERFACE */
};

struct _mod_dhcpv6_uci {
    amxm_shared_object_t* so;
};

static struct _mod_dhcpv6_uci uci;

static char* get_tr181_interface_path(const char* interface) {
    amxc_var_t ret;
    amxc_var_init(&ret);
    amxc_string_t path;
    amxc_string_init(&path, 0);
    amxb_bus_ctx_t* ctx = amxb_be_who_has("IP.");
    char* result = NULL;

    amxc_string_setf(&path, "IP.Interface.[Alias=='%s'].", interface);
    amxb_get(ctx, amxc_string_get(&path, 0), 0, &ret, 3);
    result = (char*) amxc_var_key(amxc_var_get_first(GET_ARG(&ret, "0")));
    if(result != NULL) {
        result = strdup(result);
    }

    amxc_var_clean(&ret);
    amxc_string_clean(&path);
    return result;
}

static void translate_tr181_to_uci(amxc_var_t* orig, amxc_var_t* dest) {
    int i;
    for(i = 0; i < DHCP6_END; i++) {
        const char* tmp = GET_CHAR(orig, tr181_translation[i].tr181);
        if((tmp != NULL) && (*tmp != '\0')) {
            amxc_var_add_key(cstring_t, dest, tr181_translation[i].uci, tmp);
        }
    }
    if(GET_ARG(orig, "StartService") != NULL) {
        bool enable = GET_BOOL(orig, "StartService");
        amxc_var_add_key(cstring_t, dest, "dhcpv6", enable ? "server" : "disable");
    }

    if(GET_ARG(orig, "dhcpv6s181alias") != NULL) {
        amxc_var_add_key(cstring_t, dest, "dhcpv6s181alias", GET_CHAR(orig, "dhcpv6s181alias"));
    }
}

static int uci_update_pool(UNUSED const char* function_name,
                           amxc_var_t* args,
                           UNUSED amxc_var_t* ret) {
    int retval = 0;
    amxc_var_t result;
    amxc_var_init(&result);
    amxc_var_t uci_args;
    amxc_var_init(&uci_args);
    amxc_var_set_type(&uci_args, AMXC_VAR_ID_HTABLE);
    const char* alias = GETP_CHAR(args, "parameters.Alias");
    when_null(alias, exit);
    retval = uci_call("get", "dhcp", alias, "dhcp", NULL, &result);
    translate_tr181_to_uci(GET_ARG(args, "parameters"), &uci_args);
    retval = uci_call((retval == 0) ? "add" : "set", "dhcp", alias, "dhcp", &uci_args, ret);
    when_failed(retval, exit);
    amxc_var_clean(ret);
    retval = uci_call("commit", "dhcp", NULL, NULL, NULL, ret);
exit:
    amxc_var_clean(&result);
    amxc_var_clean(&uci_args);
    return retval;
}

static int uci_remove_pool(UNUSED const char* function_name,
                           UNUSED amxc_var_t* args,
                           amxc_var_t* ret) {
    int retval = 0;
    const char* alias = GETP_CHAR(args, "parameters.Alias");
    amxc_var_t uci_args;
    amxc_var_init(&uci_args);
    amxc_var_set_type(&uci_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &uci_args, "dhcpv6", "disable");
    retval = uci_call("set", "dhcp", alias, "dhcp", &uci_args, ret);
    when_failed(retval, exit);
    amxc_var_clean(ret);
    retval = uci_call("commit", "dhcp", NULL, NULL, NULL, ret);
exit:
    amxc_var_clean(&uci_args);
    return retval;
}

static void uci_build_pool(const char* alias, const amxc_var_t* section) {
    bool enable = true;
    const char* status = NULL;
    const char* ignore = GET_CHAR(section, "ignore");
    const char* tr181alias = GET_CHAR(section, "dhcpv6s181alias");
    char* interface = get_tr181_interface_path(GET_CHAR(section, "interface"));
    amxc_var_t* parameters = NULL;
    amxc_var_t ret;
    amxc_var_t data;
    amxc_var_init(&ret);
    amxc_var_init(&data);

    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    parameters = amxc_var_add_key(amxc_htable_t, &data, PARAMS, NULL);

    if(ignore != NULL) {
        enable = !(strcmp(ignore, "1") == 0);
    }
    amxc_var_add_key(bool, parameters, "Enable", enable);

    amxc_var_add_key(cstring_t, parameters, "Alias", (tr181alias == NULL) ? alias : tr181alias);
    amxc_var_add_key(cstring_t, parameters, "Interface", interface);

    if(interface == NULL) {
        status = "Error_Misconfigured";
    } else if(enable) {
        status = "Enabled";
    } else {
        status = "Disabled";
    }
    amxc_var_add_key(cstring_t, parameters, "Status", status);

    amxm_execute_function("self", MOD_DM_MNGR, "add-pool", &data, &ret);

    amxc_var_clean(&data);
    amxc_var_clean(&ret);
    free(interface);
}

static void uci_read(void) {
    amxc_var_t result;
    amxc_var_init(&result);
    when_failed(uci_call("get", "dhcp", NULL, "dhcp", NULL, &result), exit);
    amxc_var_for_each(section, GETP_ARG(&result, "0.values")) {
        const char* dhcpv6 = GET_CHAR(section, "dhcpv6");
        if((dhcpv6 != NULL) && (strcmp(dhcpv6, "server") == 0)) {
            uci_build_pool(amxc_var_key(section), section);
        }
    }

exit:
    amxc_var_clean(&result);
}

static int uci_reload(UNUSED const char* function_name,
                      UNUSED amxc_var_t* args,
                      UNUSED amxc_var_t* ret) {
    uci_read();
    return 0;
}

static AMXM_CONSTRUCTOR dhcpv6_uci_start(void) {
    amxc_var_t data;
    amxc_var_t ret;
    amxm_module_t* mod = NULL;

    amxc_var_init(&data);
    amxc_var_init(&ret);

    uci.so = amxm_so_get_current();

    amxm_module_register(&mod, uci.so, MOD_DHCPV6S_UCI);
    amxm_module_add_function(mod, "update-pool", uci_update_pool);
    amxm_module_add_function(mod, "remove-pool", uci_remove_pool);
    amxm_module_add_function(mod, "uci-reload", uci_reload);

    amxc_var_clean(&data);
    amxc_var_clean(&ret);

    return 0;
}

static AMXM_DESTRUCTOR dhcpv6_uci_stop(void) {
    uci.so = NULL;
    return 0;
}
