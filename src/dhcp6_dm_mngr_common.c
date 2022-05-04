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

static void dm_mngr_set_parameters(amxd_trans_t* transaction, amxc_var_t* parameters) {
    amxc_var_for_each(param, parameters) {
        const char* param_name = amxc_var_key(param);
        amxd_trans_set_param(transaction, param_name, param);
    }
}

int dm_mngr_create(amxd_object_t* object,
                   const char* alias,
                   amxc_var_t* parameters,
                   UNUSED amxc_var_t* ret) {
    int retval = -1;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_trans_t transaction;

    amxd_trans_init(&transaction);
    amxd_trans_set_attr(&transaction, amxd_tattr_change_ro, true);

    amxd_trans_select_object(&transaction, object);
    amxd_trans_add_inst(&transaction, 0, alias);
    dm_mngr_set_parameters(&transaction, parameters);

    if(amxd_trans_apply(&transaction, dm) == amxd_status_ok) {
        amxc_var_set(uint32_t, ret, amxd_object_get_index(transaction.current));
        retval = 0;
    }

    amxd_trans_clean(&transaction);
    return retval;
}

int dm_mngr_update(amxd_object_t* object,
                   amxc_var_t* parameters) {

    int retval = -1;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_trans_t transaction;

    amxd_trans_init(&transaction);
    amxd_trans_set_attr(&transaction, amxd_tattr_change_ro, true);

    amxd_trans_select_object(&transaction, object);
    dm_mngr_set_parameters(&transaction, parameters);

    if(amxd_trans_apply(&transaction, dm) == amxd_status_ok) {
        retval = 0;
    }

    amxd_trans_clean(&transaction);
    return retval;
}

int dm_mngr_remove(amxd_object_t* object,
                   const char* alias) {
    int retval = -1;
    amxd_dm_t* dm = dhcp6_get_dm();
    amxd_trans_t transaction;

    amxd_trans_init(&transaction);

    amxd_trans_select_object(&transaction, object);
    amxd_trans_del_inst(&transaction, 0, alias);

    if(amxd_trans_apply(&transaction, dm) == amxd_status_ok) {
        retval = 0;
    }

    amxd_trans_clean(&transaction);
    return retval;
}
