// Tabela de extensao do vise-menu (ABI 1.2). Copiada de VISE sdk/examples/custom_menu_plugin.cpp
// (letilav0, licenca MIT).
#pragma once
#include <vise.h>
typedef uint64_t vise_menu_ext_handle_t;
typedef void (VISE_CALL *vise_menu_action_fn)(void* user);
typedef void (VISE_CALL *vise_menu_toggle_fn)(void* user, int32_t enabled);
typedef void (VISE_CALL *vise_menu_int_fn)(void* user, int32_t value);
typedef void (VISE_CALL *vise_menu_float_fn)(void* user, float value);
typedef struct vise_menu_ext_v1 {
    uint32_t size; uint16_t abi_major; uint16_t abi_minor;
    vise_status_t (VISE_CALL *register_submenu)(const char*, const char*, const char*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *unregister_submenu)(vise_menu_ext_handle_t);
    vise_status_t (VISE_CALL *register_action)(const char*, const char*, const char*, vise_menu_action_fn, void*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *register_toggle)(const char*, const char*, const char*, int32_t, vise_menu_toggle_fn, void*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *unregister_item)(vise_menu_ext_handle_t);
    vise_status_t (VISE_CALL *set_toggle_state)(vise_menu_ext_handle_t, int32_t);
    int32_t (VISE_CALL *is_menu_open)(void);
    vise_status_t (VISE_CALL *register_int)(const char*, const char*, const char*, int32_t, int32_t, int32_t, int32_t, vise_menu_int_fn, void*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *register_float)(const char*, const char*, const char*, float, float, float, float, vise_menu_float_fn, void*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *register_list)(const char*, const char*, const char*, const char* const*, uint32_t, int32_t, vise_menu_int_fn, void*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *register_header)(const char*, const char*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *set_int)(vise_menu_ext_handle_t, int32_t);
    vise_status_t (VISE_CALL *set_float)(vise_menu_ext_handle_t, float);
    vise_status_t (VISE_CALL *set_list_index)(vise_menu_ext_handle_t, int32_t);
    vise_status_t (VISE_CALL *register_info)(const char*, const char*, const char*, vise_menu_ext_handle_t*);
    vise_status_t (VISE_CALL *set_info_text)(vise_menu_ext_handle_t, const char*);
    vise_status_t (VISE_CALL *set_label)(vise_menu_ext_handle_t, const char*);
    vise_status_t (VISE_CALL *set_description)(vise_menu_ext_handle_t, const char*);
    vise_status_t (VISE_CALL *set_visible)(vise_menu_ext_handle_t, int32_t);
} vise_menu_ext_v1;
typedef const vise_menu_ext_v1* (VISE_CALL *vise_menu_get_ext_v1_fn)(void);
