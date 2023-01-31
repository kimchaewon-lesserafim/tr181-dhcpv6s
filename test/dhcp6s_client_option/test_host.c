/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2023 SoftAtHome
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
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxc/amxc_macros.h>
#include <amxd/amxd_transaction.h>
#include <amxo/amxo.h>

#include "mock_backend.h"
#include "test_host.h"

#include "dm_dhcp6.h"

static amxd_dm_t dm;
static amxo_parser_t parser;

#define COMPARE(DBG, VAL_A, VAL_B) do { \
        amxc_var_t* a = (amxc_var_t*) VAL_A; \
        amxc_var_t* b = (amxc_var_t*) VAL_B; \
        int result = -1; \
        print_message("<" DBG " from plugin>\n"); \
        amxc_var_dump(a, 1); \
        print_message("<" DBG " from unit test>\n"); \
        amxc_var_dump(b, 1); \
        if((amxc_var_compare(a, b, &result) != 0) || \
           (result != 0)) { \
            return 0; \
        } \
} while(0);

static int host_equal_check(const LargestIntegralType value, const LargestIntegralType check_value_data) {
    COMPARE("dns host", value, check_value_data);
    return 1;
}

static void handle_events(void) {
    while(amxp_signal_read() == 0) {
    }
}

static amxd_status_t _SetHost(UNUSED amxd_object_t* object,
                              UNUSED amxd_function_t* func,
                              amxc_var_t* args,
                              UNUSED amxc_var_t* ret) {
    check_expected(args);
    amxc_var_set(cstring_t, ret, "host-1"); // return Alias
    return amxd_status_ok;
}

static amxd_status_t _RemoveHost(UNUSED amxd_object_t* object,
                                 UNUSED amxd_function_t* func,
                                 amxc_var_t* args,
                                 UNUSED amxc_var_t* ret) {
    check_expected(args);
    return amxd_status_ok;
}

int test_host_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;
    int retval = -1;
    const char* odl =
        "%define {"
        "    object NetModel {"
        "    }"
        "    object DNS {"
        "        string SetHost(%in string Alias, %in string Name, %in string Origin, %in bool Enable, %in string Interface, %in csv_string IPAddresses, %in bool Exclusive);"
        "        void RemoveHost(%in %mandatory string Alias);"
        "    }"
        "}"
        "%populate {"
        "    object DHCPv6.Server.Pool {"
        "        instance add(\"lan\") {"
        "            parameter Interface = \"Device.IP.Interface.3.\";"
        "            object Client {"
        "                instance add(\"client-1\") {"
        "                    object IPv6Address {"
        "                        instance add() {"
        "                            parameter IPAddress = \"2001:db8::150\";"
        "                        }"
        "                        instance add() {"
        "                            parameter IPAddress = \"2001:db8::151\";"
        "                        }"
        "                    }"
        "                }"
        "            }"
        "        }"
        "    }"
        "}";

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    dummy_backend_init(&dm, &parser);

    assert_int_equal(amxo_resolver_ftab_add(&parser, "dhcps_client_option_hostname_added", AMXO_FUNC(_dhcps_client_option_hostname_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "dhcps_client_option_destroy", AMXO_FUNC(_dhcps_client_option_destroy)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "dhcps_client_option_hostname_ipaddress_changed", AMXO_FUNC(_dhcps_client_option_hostname_ipaddress_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "dhcps_client_option_hostname_active_changed", AMXO_FUNC(_dhcps_client_option_hostname_active_changed)), 0);

    retval = amxo_parser_parse_file(&parser, "../../odl/dhcpv6s-manager_definition.odl", root_obj);
    printf("PARSER MESSAGE = %s\n", amxc_string_get(&parser.msg, 0));
    assert_int_equal(retval, 0);

    // mock DNS
    assert_int_equal(amxo_resolver_ftab_add(&parser, "SetHost", AMXO_FUNC(_SetHost)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "RemoveHost", AMXO_FUNC(_RemoveHost)), 0);

    retval = amxo_parser_parse_string(&parser, odl, root_obj);
    printf("PARSER MESSAGE = %s\n", amxc_string_get(&parser.msg, 0));
    assert_int_equal(retval, 0);

    handle_events();
    assert_int_equal(_dhcp6_main(0, &dm, &parser), 0);
    return 0;
}

int test_host_teardown(UNUSED void** state) {
    assert_int_equal(_dhcp6_main(1, &dm, &parser), 0);

    dummy_backend_clean();

    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

void test_add_option_39_client_fqdn(UNUSED void** state) {
    amxd_trans_t trans;
    int rv = -1;
    amxc_var_t expected_args;

    amxc_var_init(&expected_args);
    amxc_var_set_type(&expected_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &expected_args, "Enable", true);
    amxc_var_add_key(bool, &expected_args, "Exclusive", true);
    amxc_var_add_key(cstring_t, &expected_args, "IPAddresses", "2001:db8::150,2001:db8::151");
    amxc_var_add_key(cstring_t, &expected_args, "Interface", "Device.IP.Interface.3.");
    amxc_var_add_key(cstring_t, &expected_args, "Name", "boris-ThinkPad-13-2nd-Gen");
    amxc_var_add_key(cstring_t, &expected_args, "Origin", "DHCPv6");

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "DHCPv6.Server.Pool.lan.Client.client-1.Option.");
    amxd_trans_add_inst(&trans, 0, "option-39");
    amxd_trans_set_value(uint8_t, &trans, "Tag", 39);
    amxd_trans_set_value(cstring_t, &trans, "Value", "0019626F7269732D5468696E6B5061642D31332D326E642D47656E03636F6D00"); // boris-ThinkPad-13-2nd-Gen.com -> ".com" so that we are sure only the hostname of the fqdn is used
    rv = amxd_trans_apply(&trans, &dm);
    assert_int_equal(rv, 0);
    amxd_trans_clean(&trans);
    expect_check(_SetHost, args, host_equal_check, &expected_args);
    handle_events();

    amxd_trans_clean(&trans);
    amxc_var_clean(&expected_args);
}

void test_add_option_39_ipaddress_changes(UNUSED void** state) {
    amxd_trans_t trans;
    int rv = -1;
    amxc_var_t expected_args;

    amxc_var_init(&expected_args);
    amxc_var_set_type(&expected_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &expected_args, "Enable", true);
    amxc_var_add_key(bool, &expected_args, "Exclusive", true);
    amxc_var_add_key(cstring_t, &expected_args, "Alias", "host-1");
    amxc_var_add_key(cstring_t, &expected_args, "IPAddresses", "2001:db8::150,2001:db8::152");
    amxc_var_add_key(cstring_t, &expected_args, "Interface", "Device.IP.Interface.3.");

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "DHCPv6.Server.Pool.lan.Client.client-1.IPv6Address.2.");
    amxd_trans_set_value(cstring_t, &trans, "IPAddress", "2001:db8::152");
    rv = amxd_trans_apply(&trans, &dm);
    assert_int_equal(rv, 0);
    amxd_trans_clean(&trans);
    expect_check(_SetHost, args, host_equal_check, &expected_args);
    handle_events();

    amxd_trans_clean(&trans);
    amxc_var_clean(&expected_args);
}

void test_add_option_39_active_changes(UNUSED void** state) {
    amxd_trans_t trans;
    int rv = -1;
    amxc_var_t expected_args;
    amxc_var_t* enable = NULL;

    amxc_var_init(&expected_args);
    amxc_var_set_type(&expected_args, AMXC_VAR_ID_HTABLE);
    enable = amxc_var_add_key(bool, &expected_args, "Enable", false);
    amxc_var_add_key(bool, &expected_args, "Exclusive", true);
    amxc_var_add_key(cstring_t, &expected_args, "Alias", "host-1");
    amxc_var_add_key(cstring_t, &expected_args, "IPAddresses", "2001:db8::150,2001:db8::152");
    amxc_var_add_key(cstring_t, &expected_args, "Interface", "Device.IP.Interface.3.");

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "DHCPv6.Server.Pool.lan.Client.client-1.");
    amxd_trans_set_value(bool, &trans, "Active", false);
    rv = amxd_trans_apply(&trans, &dm);
    assert_int_equal(rv, 0);
    amxd_trans_clean(&trans);
    expect_check(_SetHost, args, host_equal_check, &expected_args);
    handle_events();

    amxc_var_set(bool, enable, true);

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "DHCPv6.Server.Pool.lan.Client.client-1.");
    amxd_trans_set_value(bool, &trans, "Active", true);
    rv = amxd_trans_apply(&trans, &dm);
    assert_int_equal(rv, 0);
    amxd_trans_clean(&trans);
    expect_check(_SetHost, args, host_equal_check, &expected_args);
    handle_events();

    amxd_trans_clean(&trans);
    amxc_var_clean(&expected_args);
}

void test_remove_option_39_client_fqdn(UNUSED void** state) {
    amxd_trans_t trans;
    int rv = -1;
    amxc_var_t expected_args;

    amxc_var_init(&expected_args);
    amxc_var_set_type(&expected_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &expected_args, "Alias", "host-1");

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "DHCPv6.Server.Pool.lan.Client.client-1.Option.");
    amxd_trans_del_inst(&trans, 0, "option-39");
    expect_check(_RemoveHost, args, host_equal_check, &expected_args); // before transaction apply because it is implemented as action handler
    rv = amxd_trans_apply(&trans, &dm);
    assert_int_equal(rv, 0);
    amxd_trans_clean(&trans);
    handle_events();

    amxd_trans_clean(&trans);
    amxc_var_clean(&expected_args);
}