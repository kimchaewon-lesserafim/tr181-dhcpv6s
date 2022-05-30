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
#include <string.h>
#include <stdlib.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "dm_dhcp6.h"
#include "dhcp6_dm_mngr.h"
#include "dhcp6_server_info.h"

#define ME "dm"

/**
 * @brief
 * Check if the given data is empty or in in a given list.
 *
 * @param object The pool object.
 * @param param NULL
 * @param reason The action identifier.
 * @param args The given string to check.
 * @param retval Variant to store the result of the action.
 * @param priv List to find the string in.
 * @return amxd_status_ok if the action is successful.
 */
amxd_status_t _check_is_empty_or_in(amxd_object_t* object,
                                    amxd_param_t* param,
                                    amxd_action_t reason,
                                    const amxc_var_t* const args,
                                    amxc_var_t* const retval,
                                    void* priv) {
    amxd_status_t status = amxd_status_unknown_error;
    SAH_TRACEZ_INFO(ME, "In check_is_empty_or_in function.");

    status = amxd_action_param_check_is_in(object, param, reason,
                                           args, retval, priv);
    if(status != amxd_status_ok) {
        char* input = amxc_var_dyncast(cstring_t, args);
        if((input == NULL) || (*input == 0)) {
            status = amxd_status_ok;
        }
        free(input);
    }
    return status;
}

amxd_status_t _check_interface_is_empty_or_exist(UNUSED amxd_object_t* object,
                                                 UNUSED amxd_param_t* param,
                                                 amxd_action_t reason,
                                                 const amxc_var_t* const args,
                                                 UNUSED amxc_var_t* const retval,
                                                 UNUSED void* priv) {
    amxd_status_t status = amxd_status_unknown_error;
    const char* intf_path = NULL;

    SAH_TRACEZ_INFO(ME, "In validating pool IP interface action handler function.");

    when_true_status(reason != action_param_validate,
                     exit,
                     status = amxd_status_function_not_implemented);

    when_null_trace(args, exit, ERROR, "Cannot get the data of the pool to remove.");

    intf_path = GET_CHAR(args, NULL);
    when_null_trace(intf_path, exit, ERROR, "Cannot get object interface path.");
    if((*intf_path == '\0') || (dm_mngr_get_interface_alias(intf_path) != NULL)) {
        status = amxd_status_ok;
    }
exit:
    return status;
}

/**
 * @brief
 * Clean all the data and update th UCI file when a pool is removed.
 *
 * @param pool The pool which is going to be removed.
 * @return amxd_status_ok if the pool can be removed.
 */
static amxd_status_t remove_pool(amxd_object_t* pool) {
    amxd_status_t status = amxd_status_unknown_error;
    char* controller = NULL;
    amxc_var_t* params = NULL;
    amxc_var_t ret;
    amxc_var_t data;

    amxc_var_init(&ret);
    amxc_var_init(&data);

    when_null_trace(pool, exit, ERROR, "Cannot get pool data.");

    status = disable_pool(pool);
    when_failed_trace(status, exit, ERROR, "Unable to disable pool.");
    server_info_clear((server_info_t*) pool->priv);

    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    params = amxc_var_add_key(amxc_htable_t, &data, PARAMS, NULL);
    when_null_trace(params, exit, ERROR, "Unable to set parameter to data variant.");
    status = amxd_object_get_params(pool, params, amxd_dm_access_protected);
    when_failed_trace(status, exit, ERROR, "Cannot get parameter from pool object.");
    status = set_alias(params);
    when_failed_trace(status, exit, ERROR, "Unable to set alias.");
    controller = amxd_object_get_value(cstring_t, pool, "Controller", NULL);
    when_null_trace(controller, exit, ERROR, "Cannot get controller from pool.");
    status = amxm_execute_function(controller,
                                   MOD_DHCPV6S_UCI,
                                   "disable-pool",
                                   &data,
                                   &ret);
    when_failed_trace(status, exit, ERROR, "Unable to remove pool from controller.");
exit:
    amxc_var_clean(&data);
    amxc_var_clean(&ret);
    free(controller);
    return status;
}

/**
 * @brief
 * Remove a pool from the DHCPv6.Server object.
 *
 * @param object The DHCPv6.Server object.
 * @param param NULL
 * @param reason The action identifier.
 * @param args The data of the pool to remove.
 * @param retval Variant to store the result of the action.
 * @param priv NULL
 * @return amxd_status_ok if the pool was successfully removed.
 */
amxd_status_t _dhcp6_remove_pool(amxd_object_t* object,
                                 amxd_param_t* param,
                                 amxd_action_t reason,
                                 const amxc_var_t* const args,
                                 amxc_var_t* const retval,
                                 void* priv) {
    amxd_status_t status = amxd_status_ok;
    amxd_object_t* instance = NULL;
    const char* name = NULL;

    SAH_TRACEZ_INFO(ME, "In removing pool action handler function.");

    when_null_trace(args, exit, ERROR, "Cannot get the data of the pool to remove.");
    when_null_trace(object, exit, ERROR, "Cannot get DHCPv6.Server object.");

    name = GET_CHAR(args, "name");
    when_null_trace(name, exit, ERROR, "Cannot get object name.");

    instance = amxd_object_get_instance(object, name, 0);
    when_null_trace(instance, exit, ERROR, "Cannot get pool instance to delete.");
    status = remove_pool(instance);
    when_failed_trace(status, exit, ERROR, "Unable to remove pool configuration.");
    status = amxd_action_object_destroy(object, param, reason, args, retval, priv);
    when_failed_trace(status, exit, ERROR, "Unable to remove pool instance");
exit:
    return status;
}