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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <amxc/amxc_macros.h>

#include "mock_netmodel.h"

netmodel_query_t* __wrap_netmodel_openQuery_getIPv6Prefixes(const char* intf,
                                                            const char* subscriber,
                                                            UNUSED const char* flag,
                                                            const char* traverse,
                                                            amxp_slot_fn_t handler,
                                                            void* userdata) {
    amxc_var_t list;
    amxc_var_t* data;
    netmodel_query_t* q = NULL;
    amxc_var_init(&list);

    amxc_var_set_type(&list, AMXC_VAR_ID_LIST);

    assert_non_null(traverse);
    assert_non_null(handler);
    assert_string_equal(subscriber, "dhcp6s-manager");
    when_false(strncmp(intf, "Device.Logical.Interface.", 25) == 0, exit);

    q = malloc(sizeof(netmodel_query_t*));

    data = amxc_var_add_new(&list);
    amxc_var_set_type(data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(uint32_t, data, "Index", 1);
    amxc_var_add_key(cstring_t, data, "Origin", "Child");
    amxc_var_add_key(cstring_t, data, "Prefix", "2a02:1802:94:40b0::/60");
    amxc_var_add_key(cstring_t, data, "PrefixStatus", "Invalid");
    amxc_var_add_key(cstring_t, data, "StaticType", "Child");

    data = amxc_var_add_new(&list);
    amxc_var_set_type(data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(uint32_t, data, "Index", 2);
    amxc_var_add_key(cstring_t, data, "Origin", "Static");
    amxc_var_add_key(cstring_t, data, "Prefix", "2a02:1802:94:40b1::/60");
    amxc_var_add_key(cstring_t, data, "PrefixStatus", "Invalid");
    amxc_var_add_key(cstring_t, data, "StaticType", "Static");

    handler(NULL, &list, userdata);
exit:
    amxc_var_clean(&list);
    return q;
}

netmodel_query_t* __wrap_netmodel_openQuery_getAddrs(const char* intf,
                                                     const char* subscriber,
                                                     UNUSED const char* flag,
                                                     const char* traverse,
                                                     amxp_slot_fn_t handler,
                                                     void* userdata) {
    amxc_var_t data;
    amxc_var_t* elem = NULL;
    netmodel_query_t* q = NULL;

    amxc_var_init(&data);
    amxc_var_set_type(&data, AMXC_VAR_ID_LIST);

    assert_non_null(traverse);
    assert_non_null(handler);
    when_false(strncmp(intf, "Device.Logical.Interface.", 25) == 0, exit);
    if(strstr(subscriber, "-option_23") != NULL) {
        elem = amxc_var_add(amxc_htable_t, &data, NULL);
        amxc_var_add_key(cstring_t, elem, "NetDevName", strncmp(intf, "Device.Logical.Interface.2", 26) == 0 ? "dummy-interface" : "dummy-interface-2");
        amxc_var_add_key(cstring_t, elem, "Address", "fe80::01");
        amxc_var_add_key(cstring_t, elem, "TypeFlags", "@lla");
        elem = amxc_var_add(amxc_htable_t, &data, NULL);
        amxc_var_add_key(cstring_t, elem, "NetDevName", strncmp(intf, "Device.Logical.Interface.2", 26) == 0 ? "dummy-interface" : "dummy-interface-2");
        amxc_var_add_key(cstring_t, elem, "Address", "2102::65");
        amxc_var_add_key(cstring_t, elem, "TypeFlags", "@gua");
    } else {
        assert_string_equal(subscriber, "dhcp6s-manager");
        elem = amxc_var_add(amxc_htable_t, &data, NULL);
        amxc_var_add_key(cstring_t, elem, "NetDevName", strncmp(intf, "Device.Logical.Interface.2", 26) == 0 ? "dummy-interface" : "dummy-interface-2");
    }

    q = malloc(sizeof(netmodel_query_t*));

    handler(NULL, &data, userdata);
exit:
    amxc_var_clean(&data);
    return q;
}

bool __wrap_netmodel_hasFlag(const char* intf,
                             UNUSED const char* flag,
                             UNUSED const char* condition,
                             UNUSED const char* traverse) {
    return strncmp(intf, "Device.Logical.Interface.", 25) == 0;
}

amxc_var_t* __wrap_netmodel_getAddrs(const char* path, const char* flag, const char* traverse) {
    amxc_var_t* list = NULL;
    amxc_var_t* data = NULL;

    when_false(strncmp(path, "Device.Logical.Interface.", 25) == 0, exit);
    assert_non_null(flag);
    assert_non_null(traverse);

    amxc_var_new(&list);
    amxc_var_set_type(list, AMXC_VAR_ID_LIST);
    data = amxc_var_add(amxc_htable_t, list, NULL);
    amxc_var_add_key(cstring_t, data, "Address", "192.168.1.42");
exit:
    return list;
}

amxc_var_t* __wrap_netmodel_getFirstParameter(const char* path, const char* name, const char* flag, const char* traverse) {
    amxc_var_t* ret = NULL;

    when_false(strncmp(path, "Device.Logical.Interface.", 25) == 0, exit);
    assert_string_equal(name, "InterfacePath");
    assert_string_equal(flag, "ip");
    assert_string_equal(traverse, "down");

    amxc_var_new(&ret);
    amxc_var_set(cstring_t, ret, "Device.IP.Interface.1.");
exit:
    return ret;
}

bool __wrap_netmodel_initialize(void) {
    return true;
}

void __wrap_netmodel_closeQuery(netmodel_query_t* query) {
    free(query);
}