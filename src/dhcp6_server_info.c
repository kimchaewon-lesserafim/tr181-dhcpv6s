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
#include <string.h>
#include <stdlib.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "dhcp6_server_info.h"
#include "dm_dhcp6.h"
#include "dhcp6_priv.h"

#define ME "dhcpv6s"

static void interface_changed_state_cb(UNUSED const char* const sig_name,
                                       const amxc_var_t* const data,
                                       void* const priv) {
    bool is_up = 0;
    server_info_t* info = (server_info_t*) priv;

    when_null(data, exit);
    when_null(info, exit);
    when_null(info->obj, exit);

    is_up = amxc_var_dyncast(bool, data);
    info->flags.bit.intf_up = is_up;
    sync_pool_status(info->obj);
exit:
    return;
}

void server_info_clear(server_info_t* info) {
    when_null(info, exit);
    if(info->q_state != NULL) {
        netmodel_closeQuery(info->q_state);
    }
    if(info->obj != NULL) {
        info->obj->priv = NULL;
    }
    free(info->intf_path);
    free(info);
exit:
    return;
}

void server_info_disable(amxd_object_t* obj) {
    server_info_t* info = NULL;
    when_null(obj, exit);
    when_null(obj->priv, exit);
    info = (server_info_t*) obj->priv;

    if(info->q_state != NULL) {
        netmodel_closeQuery(info->q_state);
        info->q_state = NULL;
    }
    if(info->intf_path != NULL) {
        free(info->intf_path);
        info->intf_path = NULL;
    }
exit:
    return;
}

void server_info_enable(amxd_object_t* obj) {
    server_info_t* info = NULL;
    char* intf_path = NULL;
    when_null(obj, exit);
    when_null(obj->priv, exit);
    info = (server_info_t*) obj->priv;

    intf_path = amxd_object_get_value(cstring_t, obj, "Interface", NULL);
    if(info->intf_path == NULL) {
        info->intf_path = intf_path;
    } else {
        free(info->intf_path);
        info->intf_path = intf_path;
    }
    info->q_state = netmodel_openQuery_isUp((const char*) info->intf_path,
                                            "dhcp6s-manager",
                                            NULL,
                                            "this",
                                            interface_changed_state_cb,
                                            (void*) info);
    if(info->q_state != NULL) {
        SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel, for intf %s",
                        info->intf_path);
    } else {
        SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
    }
exit:
    return;
}

void server_info_create(amxd_object_t* obj) {
    server_info_t* info = NULL;

    info = (server_info_t*) calloc(1, sizeof(server_info_t));
    obj->priv = info;
    info->obj = obj;
    info->flags.all_flags = 0;
    return;
}