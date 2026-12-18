// Static Windows ABI adapters for the supported xrizer interface versions.
#include "vx.h"
#include "xrizer_guest_bridge.h"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { float m[4][4]; } matrix44;
typedef struct { float m[3][4]; } matrix34;
typedef struct { const void *vertices; uint32_t triangles; } hidden_mesh;
typedef struct { void **vtable; void *native; } guest_object;
typedef int (*native_init_fn)(void *, int, const char *);
typedef void (*native_cleanup_fn)(void *);
typedef void *(*native_interface_fn)(void *, const char *, int *);
typedef uint8_t (*native_present_fn)(void *);
typedef const char *(*native_error_fn)(void *, int);
typedef int (*native_version_fn)(void *, const char *);
typedef uint32_t (*native_role_fn)(void *, int);
typedef uint8_t (*native_poll_event_fn)(void *, void *, uint32_t);
typedef void (*native_dxgi_output_fn)(void *, int32_t *);
typedef uint32_t (*native_string_property_fn)(void *, uint32_t, int, char *, uint32_t, int *);
typedef void (*native_size_fn)(void *, uint32_t *, uint32_t *);
typedef matrix44 (*native_projection_fn)(void *, int, float, float);
typedef void (*native_raw_fn)(void *, int, float *, float *, float *, float *);
typedef hidden_mesh (*native_hidden_mesh_fn)(void *, int, int);
typedef matrix34 (*native_transform_fn)(void *, int);
typedef matrix44 (*native_projection_c_fn)(int, float, float);
typedef matrix34 (*native_transform_c_fn)(int);
typedef int (*native_wait_fn)(void *, void *, uint32_t, void *, uint32_t);
typedef int (*native_one_pose_fn)(void *, uint32_t, void *, void *);
typedef void (*native_handoff_fn)(void *);
typedef uint8_t (*native_frame_timing_fn)(void *, void *, uint32_t);
typedef void (*native_tracking_fn)(void *, int);
typedef int (*native_submit_fn)(void *, int, const void *, const void *, int);
typedef int (*native_device_class_fn)(void *, uint32_t);
typedef uint8_t (*native_device_bool_fn)(void *, uint32_t);
typedef uint8_t (*native_bool_property_fn)(void *, uint32_t, int, int *);
typedef float (*native_float_property_fn)(void *, uint32_t, int, int *);
typedef int32_t (*native_int32_property_fn)(void *, uint32_t, int, int *);
typedef uint64_t (*native_uint64_property_fn)(void *, uint32_t, int, int *);
typedef uint8_t (*native_controller_state_fn)(void *, uint32_t, void *, uint32_t);
typedef uint8_t (*native_controller_state_pose_fn)(void *, int, uint32_t, void *, uint32_t, void *);
typedef void (*native_haptic_fn)(void *, uint32_t, uint32_t, uint16_t);
// VRControllerState001_t (openvr.h): `#pragma pack(4)` on Linux/Apple only, so the native (xrizer) copy is 60 bytes
// with the two button masks at 4 and 12, while the Windows guest's is 64 bytes with them at 8 and 16 (natural
// alignment) and the five axes at 24 instead of 20.
typedef struct { uint32_t packet; uint64_t pressed, touched; float axis[10]; } __attribute__((packed, aligned(4))) native_controller_state;
typedef struct { uint32_t packet, pad; uint64_t pressed, touched; float axis[10]; } guest_controller_state;
_Static_assert(sizeof(native_controller_state) == 60 && __builtin_offsetof(native_controller_state, pressed) == 4 &&
               __builtin_offsetof(native_controller_state, axis) == 20, "Apple VRControllerState001_t");
_Static_assert(sizeof(guest_controller_state) == 64 && __builtin_offsetof(guest_controller_state, pressed) == 8 &&
               __builtin_offsetof(guest_controller_state, axis) == 24, "Windows VRControllerState001_t");
// system_table has 48 slots: the 47 of IVRSystem_019 and the one more of IVRSystem_020, which is handed out as the same object
// (see core_interface).
static void *core_table[7], *system_table[48], *compositor_table[44], *system_fns[47], *compositor_fns[44];
static guest_object core = {core_table, NULL}, system_object = {system_table, NULL}, compositor = {compositor_table, NULL};
static void *overlay_table[82];   // IVROverlay_018 (below)
static guest_object overlay = {overlay_table, NULL};
static void *rendermodels_table[18], *rendermodels_fns[18], *settings_table[12];   // IVRRenderModels_005, IVRSettings_002 (below)
static guest_object rendermodels_object = {rendermodels_table, NULL}, settings_object = {settings_table, NULL};
// OpenVR 2.5.1 interfaces (Unity XRSDKOpenVR / VRChat):
static void *system22_table[46], *system22_fns[46];
static guest_object system22_object = {system22_table, NULL};
static void *comp28_table[52], *comp28_fns[52];
static guest_object comp28_object = {comp28_table, NULL};
static void *chap_table[9], *chap_fns[9];
static guest_object chap_object = {chap_table, NULL};
static void *ovview_table[4], *ovview_fns[4];
static guest_object ovview_object = {ovview_table, NULL};
static void *ov27_table[77], *ov27_fns[77];
static guest_object ov27_object = {ov27_table, NULL};
static void *input10_table[30], *input10_fns[30];
static guest_object input10_object = {input10_table, NULL};
static void *settings3_table[11], *settings3_fns[11];
static guest_object settings3_object = {settings3_table, NULL};
static void *apps7_table[30], *apps7_fns[30];
static guest_object apps7_object = {apps7_table, NULL};
static void *rm6_table[19], *rm6_fns[19];
static guest_object rm6_object = {rm6_table, NULL};
static void *ss1_table[7], *ss1_fns[7];
static guest_object ss1_object = {ss1_table, NULL};
// OpenVR 2.15.6 interfaces (PAYDAY 2 Update 247+):
static void *system26_table[51], *system26_fns[51];
static guest_object system26_object = {system26_table, NULL};
static void *comp29_table[53], *comp29_fns[53];
static guest_object comp29_object = {comp29_table, NULL};
static void *ov28_table[82], *ov28_fns[82];
static guest_object ov28_object = {ov28_table, NULL};
extern __thread int vx_in_wait;
__attribute__((weak)) void vx_xrizer_guest_d3d_set_slice(uint32_t slice) { (void)slice; }
__attribute__((weak)) int vx_xrizer_guest_d3d_size(void *handle, uint32_t *w, uint32_t *h) { (void)handle; (void)w; (void)h; return -1; }
static void **native_system_fns, **native_compositor_fns, **native_rendermodels_fns;
static int initialized, cleaned, consumed;

static void require(int ok) { if (!ok) { vx_log("xrizer_guest_bridge: invalid fixture state/argument"); abort(); } }
static void **native_table(guest_object *self) { require(self && self->native); return *(void ***)self->native; }
static void unsupported_slot(const char *interface, unsigned slot) {
    vx_log("xrizer_guest_bridge: unsupported %s slot %u", interface, slot);
#ifdef __aarch64__
    { void xa_report(void); xa_report(); }
#endif
    abort();
}
static WINAPI void unsupported_core_0(void) { unsupported_slot("IVRClientCore_003", 0); }
static WINAPI void unsupported_core_1(void) { unsupported_slot("IVRClientCore_003", 1); }
static WINAPI void unsupported_core_2(void) { unsupported_slot("IVRClientCore_003", 2); }
static WINAPI void unsupported_core_3(void) { unsupported_slot("IVRClientCore_003", 3); }
static WINAPI void unsupported_core_4(void) { unsupported_slot("IVRClientCore_003", 4); }
static WINAPI void unsupported_core_5(void) { unsupported_slot("IVRClientCore_003", 5); }
static WINAPI void unsupported_core_6(void) { unsupported_slot("IVRClientCore_003", 6); }
static WINAPI void unsupported_system_0(void) { unsupported_slot("IVRSystem_019", 0); }
static WINAPI void unsupported_system_1(void) { unsupported_slot("IVRSystem_019", 1); }
static WINAPI void unsupported_system_2(void) { unsupported_slot("IVRSystem_019", 2); }
static WINAPI void unsupported_system_3(void) { unsupported_slot("IVRSystem_019", 3); }
static WINAPI void unsupported_system_4(void) { unsupported_slot("IVRSystem_019", 4); }
static WINAPI void unsupported_system_5(void) { unsupported_slot("IVRSystem_019", 5); }
static WINAPI void unsupported_system_6(void) { unsupported_slot("IVRSystem_019", 6); }
static WINAPI void unsupported_system_7(void) { unsupported_slot("IVRSystem_019", 7); }
static WINAPI void unsupported_system_8(void) { unsupported_slot("IVRSystem_019", 8); }
static WINAPI void unsupported_system_9(void) { unsupported_slot("IVRSystem_019", 9); }
static WINAPI void unsupported_system_10(void) { unsupported_slot("IVRSystem_019", 10); }
static WINAPI void unsupported_system_11(void) { unsupported_slot("IVRSystem_019", 11); }
static WINAPI void unsupported_system_12(void) { unsupported_slot("IVRSystem_019", 12); }
static WINAPI void unsupported_system_13(void) { unsupported_slot("IVRSystem_019", 13); }
static WINAPI void unsupported_system_14(void) { unsupported_slot("IVRSystem_019", 14); }
static WINAPI void unsupported_system_15(void) { unsupported_slot("IVRSystem_019", 15); }
static WINAPI void unsupported_system_16(void) { unsupported_slot("IVRSystem_019", 16); }
static WINAPI void unsupported_system_17(void) { unsupported_slot("IVRSystem_019", 17); }
static WINAPI void unsupported_system_18(void) { unsupported_slot("IVRSystem_019", 18); }
static WINAPI void unsupported_system_19(void) { unsupported_slot("IVRSystem_019", 19); }
static WINAPI void unsupported_system_20(void) { unsupported_slot("IVRSystem_019", 20); }
static WINAPI void unsupported_system_21(void) { unsupported_slot("IVRSystem_019", 21); }
static WINAPI void unsupported_system_22(void) { unsupported_slot("IVRSystem_019", 22); }
static WINAPI void unsupported_system_23(void) { unsupported_slot("IVRSystem_019", 23); }
static WINAPI void unsupported_system_24(void) { unsupported_slot("IVRSystem_019", 24); }
static WINAPI void unsupported_system_25(void) { unsupported_slot("IVRSystem_019", 25); }
static WINAPI void unsupported_system_26(void) { unsupported_slot("IVRSystem_019", 26); }
static WINAPI void unsupported_system_27(void) { unsupported_slot("IVRSystem_019", 27); }
static WINAPI void unsupported_system_28(void) { unsupported_slot("IVRSystem_019", 28); }
static WINAPI void unsupported_system_29(void) { unsupported_slot("IVRSystem_019", 29); }
static WINAPI void unsupported_system_30(void) { unsupported_slot("IVRSystem_019", 30); }
static WINAPI void unsupported_system_31(void) { unsupported_slot("IVRSystem_019", 31); }
static WINAPI void unsupported_system_32(void) { unsupported_slot("IVRSystem_019", 32); }
static WINAPI void unsupported_system_33(void) { unsupported_slot("IVRSystem_019", 33); }
static WINAPI void unsupported_system_34(void) { unsupported_slot("IVRSystem_019", 34); }
static WINAPI void unsupported_system_35(void) { unsupported_slot("IVRSystem_019", 35); }
static WINAPI void unsupported_system_36(void) { unsupported_slot("IVRSystem_019", 36); }
static WINAPI void unsupported_system_37(void) { unsupported_slot("IVRSystem_019", 37); }
static WINAPI void unsupported_system_38(void) { unsupported_slot("IVRSystem_019", 38); }
static WINAPI void unsupported_system_39(void) { unsupported_slot("IVRSystem_019", 39); }
static WINAPI void unsupported_system_40(void) { unsupported_slot("IVRSystem_019", 40); }
static WINAPI void unsupported_system_41(void) { unsupported_slot("IVRSystem_019", 41); }
static WINAPI void unsupported_system_42(void) { unsupported_slot("IVRSystem_019", 42); }
static WINAPI void unsupported_system_43(void) { unsupported_slot("IVRSystem_019", 43); }
static WINAPI void unsupported_system_44(void) { unsupported_slot("IVRSystem_019", 44); }
static WINAPI void unsupported_system_45(void) { unsupported_slot("IVRSystem_019", 45); }
static WINAPI void unsupported_system_46(void) { unsupported_slot("IVRSystem_019", 46); }
static WINAPI void unsupported_system_47(void) { unsupported_slot("IVRSystem_020", 47); }
static WINAPI void unsupported_compositor_0(void) { unsupported_slot("IVRCompositor_022", 0); }
static WINAPI void unsupported_compositor_1(void) { unsupported_slot("IVRCompositor_022", 1); }
static WINAPI void unsupported_compositor_2(void) { unsupported_slot("IVRCompositor_022", 2); }
static WINAPI void unsupported_compositor_3(void) { unsupported_slot("IVRCompositor_022", 3); }
static WINAPI void unsupported_compositor_4(void) { unsupported_slot("IVRCompositor_022", 4); }
static WINAPI void unsupported_compositor_5(void) { unsupported_slot("IVRCompositor_022", 5); }
static WINAPI void unsupported_compositor_6(void) { unsupported_slot("IVRCompositor_022", 6); }
static WINAPI void unsupported_compositor_7(void) { unsupported_slot("IVRCompositor_022", 7); }
static WINAPI void unsupported_compositor_8(void) { unsupported_slot("IVRCompositor_022", 8); }
static WINAPI void unsupported_compositor_9(void) { unsupported_slot("IVRCompositor_022", 9); }
static WINAPI void unsupported_compositor_10(void) { unsupported_slot("IVRCompositor_022", 10); }
static WINAPI void unsupported_compositor_11(void) { unsupported_slot("IVRCompositor_022", 11); }
static WINAPI void unsupported_compositor_12(void) { unsupported_slot("IVRCompositor_022", 12); }
static WINAPI void unsupported_compositor_13(void) { unsupported_slot("IVRCompositor_022", 13); }
static WINAPI void unsupported_compositor_14(void) { unsupported_slot("IVRCompositor_022", 14); }
static WINAPI void unsupported_compositor_15(void) { unsupported_slot("IVRCompositor_022", 15); }
static WINAPI void unsupported_compositor_16(void) { unsupported_slot("IVRCompositor_022", 16); }
static WINAPI void unsupported_compositor_17(void) { unsupported_slot("IVRCompositor_022", 17); }
static WINAPI void unsupported_compositor_18(void) { unsupported_slot("IVRCompositor_022", 18); }
static WINAPI void unsupported_compositor_19(void) { unsupported_slot("IVRCompositor_022", 19); }
static WINAPI void unsupported_compositor_20(void) { unsupported_slot("IVRCompositor_022", 20); }
static WINAPI void unsupported_compositor_21(void) { unsupported_slot("IVRCompositor_022", 21); }
static WINAPI void unsupported_compositor_22(void) { unsupported_slot("IVRCompositor_022", 22); }
static WINAPI void unsupported_compositor_23(void) { unsupported_slot("IVRCompositor_022", 23); }
static WINAPI void unsupported_compositor_24(void) { unsupported_slot("IVRCompositor_022", 24); }
static WINAPI void unsupported_compositor_25(void) { unsupported_slot("IVRCompositor_022", 25); }
static WINAPI void unsupported_compositor_26(void) { unsupported_slot("IVRCompositor_022", 26); }
static WINAPI void unsupported_compositor_27(void) { unsupported_slot("IVRCompositor_022", 27); }
static WINAPI void unsupported_compositor_28(void) { unsupported_slot("IVRCompositor_022", 28); }
static WINAPI void unsupported_compositor_29(void) { unsupported_slot("IVRCompositor_022", 29); }
static WINAPI void unsupported_compositor_30(void) { unsupported_slot("IVRCompositor_022", 30); }
static WINAPI void unsupported_compositor_31(void) { unsupported_slot("IVRCompositor_022", 31); }
static WINAPI void unsupported_compositor_32(void) { unsupported_slot("IVRCompositor_022", 32); }
static WINAPI void unsupported_compositor_33(void) { unsupported_slot("IVRCompositor_022", 33); }
static WINAPI void unsupported_compositor_34(void) { unsupported_slot("IVRCompositor_022", 34); }
static WINAPI void unsupported_compositor_35(void) { unsupported_slot("IVRCompositor_022", 35); }
static WINAPI void unsupported_compositor_36(void) { unsupported_slot("IVRCompositor_022", 36); }
static WINAPI void unsupported_compositor_37(void) { unsupported_slot("IVRCompositor_022", 37); }
static WINAPI void unsupported_compositor_38(void) { unsupported_slot("IVRCompositor_022", 38); }
static WINAPI void unsupported_compositor_39(void) { unsupported_slot("IVRCompositor_022", 39); }
static WINAPI void unsupported_compositor_40(void) { unsupported_slot("IVRCompositor_022", 40); }
static WINAPI void unsupported_compositor_41(void) { unsupported_slot("IVRCompositor_022", 41); }
static WINAPI void unsupported_compositor_42(void) { unsupported_slot("IVRCompositor_022", 42); }
static WINAPI void unsupported_compositor_43(void) { unsupported_slot("IVRCompositor_022", 43); }
static WINAPI void unsupported_fns_0(void) { unsupported_slot("FnTable:IVRSystem_019", 0); }
static WINAPI void unsupported_fns_1(void) { unsupported_slot("FnTable:IVRSystem_019", 1); }
static WINAPI void unsupported_fns_2(void) { unsupported_slot("FnTable:IVRSystem_019", 2); }
static WINAPI void unsupported_fns_3(void) { unsupported_slot("FnTable:IVRSystem_019", 3); }
static WINAPI void unsupported_fns_4(void) { unsupported_slot("FnTable:IVRSystem_019", 4); }
static WINAPI void unsupported_fns_5(void) { unsupported_slot("FnTable:IVRSystem_019", 5); }
static WINAPI void unsupported_fns_6(void) { unsupported_slot("FnTable:IVRSystem_019", 6); }
static WINAPI void unsupported_fns_7(void) { unsupported_slot("FnTable:IVRSystem_019", 7); }
static WINAPI void unsupported_fns_8(void) { unsupported_slot("FnTable:IVRSystem_019", 8); }
static WINAPI void unsupported_fns_9(void) { unsupported_slot("FnTable:IVRSystem_019", 9); }
static WINAPI void unsupported_fns_10(void) { unsupported_slot("FnTable:IVRSystem_019", 10); }
static WINAPI void unsupported_fns_11(void) { unsupported_slot("FnTable:IVRSystem_019", 11); }
static WINAPI void unsupported_fns_12(void) { unsupported_slot("FnTable:IVRSystem_019", 12); }
static WINAPI void unsupported_fns_13(void) { unsupported_slot("FnTable:IVRSystem_019", 13); }
static WINAPI void unsupported_fns_14(void) { unsupported_slot("FnTable:IVRSystem_019", 14); }
static WINAPI void unsupported_fns_15(void) { unsupported_slot("FnTable:IVRSystem_019", 15); }
static WINAPI void unsupported_fns_16(void) { unsupported_slot("FnTable:IVRSystem_019", 16); }
static WINAPI void unsupported_fns_17(void) { unsupported_slot("FnTable:IVRSystem_019", 17); }
static WINAPI void unsupported_fns_18(void) { unsupported_slot("FnTable:IVRSystem_019", 18); }
static WINAPI void unsupported_fns_19(void) { unsupported_slot("FnTable:IVRSystem_019", 19); }
static WINAPI void unsupported_fns_20(void) { unsupported_slot("FnTable:IVRSystem_019", 20); }
static WINAPI void unsupported_fns_21(void) { unsupported_slot("FnTable:IVRSystem_019", 21); }
static WINAPI void unsupported_fns_22(void) { unsupported_slot("FnTable:IVRSystem_019", 22); }
static WINAPI void unsupported_fns_23(void) { unsupported_slot("FnTable:IVRSystem_019", 23); }
static WINAPI void unsupported_fns_24(void) { unsupported_slot("FnTable:IVRSystem_019", 24); }
static WINAPI void unsupported_fns_25(void) { unsupported_slot("FnTable:IVRSystem_019", 25); }
static WINAPI void unsupported_fns_26(void) { unsupported_slot("FnTable:IVRSystem_019", 26); }
static WINAPI void unsupported_fns_27(void) { unsupported_slot("FnTable:IVRSystem_019", 27); }
static WINAPI void unsupported_fns_28(void) { unsupported_slot("FnTable:IVRSystem_019", 28); }
static WINAPI void unsupported_fns_29(void) { unsupported_slot("FnTable:IVRSystem_019", 29); }
static WINAPI void unsupported_fns_30(void) { unsupported_slot("FnTable:IVRSystem_019", 30); }
static WINAPI void unsupported_fns_31(void) { unsupported_slot("FnTable:IVRSystem_019", 31); }
static WINAPI void unsupported_fns_32(void) { unsupported_slot("FnTable:IVRSystem_019", 32); }
static WINAPI void unsupported_fns_33(void) { unsupported_slot("FnTable:IVRSystem_019", 33); }
static WINAPI void unsupported_fns_34(void) { unsupported_slot("FnTable:IVRSystem_019", 34); }
static WINAPI void unsupported_fns_35(void) { unsupported_slot("FnTable:IVRSystem_019", 35); }
static WINAPI void unsupported_fns_36(void) { unsupported_slot("FnTable:IVRSystem_019", 36); }
static WINAPI void unsupported_fns_37(void) { unsupported_slot("FnTable:IVRSystem_019", 37); }
static WINAPI void unsupported_fns_38(void) { unsupported_slot("FnTable:IVRSystem_019", 38); }
static WINAPI void unsupported_fns_39(void) { unsupported_slot("FnTable:IVRSystem_019", 39); }
static WINAPI void unsupported_fns_40(void) { unsupported_slot("FnTable:IVRSystem_019", 40); }
static WINAPI void unsupported_fns_41(void) { unsupported_slot("FnTable:IVRSystem_019", 41); }
static WINAPI void unsupported_fns_42(void) { unsupported_slot("FnTable:IVRSystem_019", 42); }
static WINAPI void unsupported_fns_43(void) { unsupported_slot("FnTable:IVRSystem_019", 43); }
static WINAPI void unsupported_fns_44(void) { unsupported_slot("FnTable:IVRSystem_019", 44); }
static WINAPI void unsupported_fns_45(void) { unsupported_slot("FnTable:IVRSystem_019", 45); }
static WINAPI void unsupported_fns_46(void) { unsupported_slot("FnTable:IVRSystem_019", 46); }
// Translate "action_manifest_path" inside startup JSON from a Windows path (Z:/... or C:\...) to a host Unix path.
static const char *translate_startup_json(const char *startup, char *buf, size_t cap) {
    if (!startup) return NULL;
    const char *key = strstr(startup, "\"action_manifest_path\"");
    if (!key) return startup;
    const char *p = key + 22;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return startup;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return startup;
    const char *val_start = p + 1;
    char win_path[4096];
    size_t wi = 0;
    const char *q = val_start;
    while (*q && *q != '"') {
        char c = *q++;
        if (c == '\\' && *q) {
            char next = *q++;
            if (next == '\\' || next == '"' || next == '/') c = next;
            else { if (wi + 1 < sizeof win_path) win_path[wi++] = c; c = next; }
        }
        if (wi + 1 < sizeof win_path) win_path[wi++] = c;
    }
    if (*q != '"') return startup;
    win_path[wi] = 0;
    char unix_path[4096];
    if (!vx_unix_path(win_path, unix_path, sizeof unix_path)) return startup;
    size_t prefix_len = (size_t)(val_start - startup);
    size_t out = 0;
    if (prefix_len >= cap) return startup;
    memcpy(buf, startup, prefix_len);
    out = prefix_len;
    for (const char *u = unix_path; *u && out + 2 < cap; u++) {
        if (*u == '\\' || *u == '"') buf[out++] = '\\';
        buf[out++] = *u;
    }
    size_t suffix_len = strlen(q);
    if (out + suffix_len + 1 > cap) return startup;
    memcpy(buf + out, q, suffix_len + 1);
    vx_log("xrizer_guest_bridge: startup action_manifest_path '%s' -> '%s'", win_path, unix_path);
    return buf;
}
static WINAPI int core_init(guest_object *self, int type, const char *startup) {
    require(self == &core && !initialized);
    char startup_buf[8192];
    const char *use_startup = translate_startup_json(startup, startup_buf, sizeof startup_buf);
    native_init_fn fn = (native_init_fn)native_table(self)[0];
    int result = fn(self->native, type, use_startup); initialized = result == 0;
    vx_log("xrizer_guest_bridge: actual native Init return %d", result); return result;
}
static WINAPI void core_cleanup(guest_object *self) {
    require(self == &core && initialized && !cleaned);
    native_cleanup_fn fn = (native_cleanup_fn)native_table(self)[1]; fn(self->native);
    cleaned = 1; initialized = 0;
    system_object.native = compositor.native = overlay.native = rendermodels_object.native = settings_object.native = NULL;
    system22_object.native = comp28_object.native = chap_object.native = ovview_object.native = NULL;
    ov27_object.native = input10_object.native = settings3_object.native = apps7_object.native = rm6_object.native = NULL;
    native_system_fns = native_compositor_fns = native_rendermodels_fns = NULL;
}
// ---- IVROverlay_018 (openvr 1.0.17 class IVROverlay, 82 slots): xrizer's own overlay interface, one typed forwarder per slot ----
// Parameters and results are declared as the header does, so the generated ABI thunks move Windows registers/stack to the
// native AAPCS64 ones (floats, 8-byte HmdVector2_t by value, 16-byte HmdRect2_t by reference on Windows, HFA natively).
typedef struct { float x, y; } overlay_vec2;
typedef struct { overlay_vec2 top_left, bottom_right; } overlay_rect2;
static const char *const overlay_names[82] = {"FindOverlay", "CreateOverlay", "DestroyOverlay", "SetHighQualityOverlay", "GetHighQualityOverlay", "GetOverlayKey", "GetOverlayName", "SetOverlayName", "GetOverlayImageData", "GetOverlayErrorNameFromEnum", "SetOverlayRenderingPid", "GetOverlayRenderingPid", "SetOverlayFlag", "GetOverlayFlag", "SetOverlayColor", "GetOverlayColor", "SetOverlayAlpha", "GetOverlayAlpha", "SetOverlayTexelAspect", "GetOverlayTexelAspect", "SetOverlaySortOrder", "GetOverlaySortOrder", "SetOverlayWidthInMeters", "GetOverlayWidthInMeters", "SetOverlayAutoCurveDistanceRangeInMeters", "GetOverlayAutoCurveDistanceRangeInMeters", "SetOverlayTextureColorSpace", "GetOverlayTextureColorSpace", "SetOverlayTextureBounds", "GetOverlayTextureBounds", "GetOverlayRenderModel", "SetOverlayRenderModel", "GetOverlayTransformType", "SetOverlayTransformAbsolute", "GetOverlayTransformAbsolute", "SetOverlayTransformTrackedDeviceRelative", "GetOverlayTransformTrackedDeviceRelative", "SetOverlayTransformTrackedDeviceComponent", "GetOverlayTransformTrackedDeviceComponent", "GetOverlayTransformOverlayRelative", "SetOverlayTransformOverlayRelative", "ShowOverlay", "HideOverlay", "IsOverlayVisible", "GetTransformForOverlayCoordinates", "PollNextOverlayEvent", "GetOverlayInputMethod", "SetOverlayInputMethod", "GetOverlayMouseScale", "SetOverlayMouseScale", "ComputeOverlayIntersection", "IsHoverTargetOverlay", "GetGamepadFocusOverlay", "SetGamepadFocusOverlay", "SetOverlayNeighbor", "MoveGamepadFocusToNeighbor", "SetOverlayDualAnalogTransform", "GetOverlayDualAnalogTransform", "SetOverlayTexture", "ClearOverlayTexture", "SetOverlayRaw", "SetOverlayFromFile", "GetOverlayTexture", "ReleaseNativeOverlayHandle", "GetOverlayTextureSize", "CreateDashboardOverlay", "IsDashboardVisible", "IsActiveDashboardOverlay", "SetDashboardOverlaySceneProcess", "GetDashboardOverlaySceneProcess", "ShowDashboard", "GetPrimaryDashboardDevice", "ShowKeyboard", "ShowKeyboardForOverlay", "GetKeyboardText", "HideKeyboard", "SetKeyboardTransformAbsolute", "SetKeyboardPositionForOverlay", "SetOverlayIntersectionMask", "GetOverlayFlags", "ShowMessageOverlay", "CloseMessageOverlay"};
static uint8_t overlay_seen[82];
// ---- keyboard: xrizer answers ShowKeyboard* with RequestFailed (the game then waits for a text that never comes) and
// GetKeyboardText is todo!(). The bridge answers success at once and delivers the result as the events SteamVR sends:
// VREvent_KeyboardDone then VREvent_KeyboardClosed (accepted), or KeyboardClosed alone (cancelled), through PollNextOverlayEvent
// (ShowKeyboardForOverlay) or IVRSystem::PollNextEvent (ShowKeyboard); GetKeyboardText then returns the text.
// Where the text comes from: a host hook (vx_xrizer_guest_set_keyboard_hook: the visionOS app opens a text field and calls
// vx_xrizer_guest_keyboard_complete when the wearer is done), or, with no hook or VXRT_KEYBOARD=auto (Mac, simulator), a
// stand-in that accepts the text the game offered at once (VXRT_KEYBOARD_TEXT overrides it; "Dragonborn" when empty).
// VXRT_KEYBOARD=test:SECONDS:TEXT is a stand-in that answers after SECONDS (checks the asynchronous path without a window).
static vx_keyboard_show_fn overlay_kbd_show_hook;
static vx_keyboard_hide_fn overlay_kbd_hide_hook;
static void *overlay_kbd_hook_context;
static struct { pthread_mutex_t lock; char text[256], offered[256]; uint64_t user; uint32_t types[2]; int next, count, to_system, open; } overlay_kbd = { PTHREAD_MUTEX_INITIALIZER };
void vx_xrizer_guest_set_keyboard_hook(vx_keyboard_show_fn show, vx_keyboard_hide_fn hide, void *context) {
    overlay_kbd_show_hook = show; overlay_kbd_hide_hook = hide; overlay_kbd_hook_context = context;
}
// The wearer finished (accepted: the text; otherwise cancelled and the offered text stays). Any thread.
void vx_xrizer_guest_keyboard_complete(const char *text, int accepted) {
    pthread_mutex_lock(&overlay_kbd.lock);
    if (!overlay_kbd.open) { pthread_mutex_unlock(&overlay_kbd.lock); vx_log("xrizer_guest_bridge: keyboard result with no keyboard open ignored"); return; }
    overlay_kbd.open = 0; overlay_kbd.next = 0;
    if (accepted) {
        snprintf(overlay_kbd.text, sizeof overlay_kbd.text, "%s", text ? text : "");
        overlay_kbd.types[0] = 1202; overlay_kbd.types[1] = 1200; overlay_kbd.count = 2;   // KeyboardDone, KeyboardClosed
    } else {
        snprintf(overlay_kbd.text, sizeof overlay_kbd.text, "%s", overlay_kbd.offered);
        overlay_kbd.types[0] = 1200; overlay_kbd.count = 1;                                // KeyboardClosed
    }
    vx_log("xrizer_guest_bridge: keyboard %s with text '%s' (%d event(s) queued for %s)", accepted ? "accepted" : "cancelled", overlay_kbd.text,
           overlay_kbd.count, overlay_kbd.to_system ? "IVRSystem::PollNextEvent" : "PollNextOverlayEvent");
    pthread_mutex_unlock(&overlay_kbd.lock);
}
static void *overlay_keyboard_test_thread(void *arg) {
    char *spec = arg;   // "SECONDS:TEXT"
    unsigned seconds = (unsigned)strtoul(spec, NULL, 10);
    const char *text = strchr(spec, ':'); text = text ? text + 1 : "";
    sleep(seconds);
    vx_xrizer_guest_keyboard_complete(text, 1);
    free(spec);
    return NULL;
}
static void overlay_keyboard_show(const char *prompt, const char *existing, uint32_t max_chars, int line_mode, uint64_t user, int to_system, const char *what) {
    const char *mode = getenv("VXRT_KEYBOARD");
    int use_hook = overlay_kbd_show_hook && !(mode && *mode);
    pthread_mutex_lock(&overlay_kbd.lock);
    snprintf(overlay_kbd.offered, sizeof overlay_kbd.offered, "%s", existing ? existing : "");
    snprintf(overlay_kbd.text, sizeof overlay_kbd.text, "%s", overlay_kbd.offered);
    overlay_kbd.user = user; overlay_kbd.to_system = to_system; overlay_kbd.next = overlay_kbd.count = 0; overlay_kbd.open = 1;
    pthread_mutex_unlock(&overlay_kbd.lock);
    vx_log("xrizer_guest_bridge: %s: prompt '%s' offered text '%s' max %u chars %s: %s", what, prompt ? prompt : "", overlay_kbd.offered, max_chars,
           line_mode ? "multi-line" : "single line", use_hook ? "host keyboard hook" : "stand-in (no on-screen keyboard)");
    if (use_hook) { overlay_kbd_show_hook(prompt ? prompt : "", overlay_kbd.offered, max_chars, line_mode == 0, overlay_kbd_hook_context); return; }
    if (mode && !strncmp(mode, "test:", 5)) {
        pthread_t t; char *spec = strdup(mode + 5);
        if (spec && !pthread_create(&t, NULL, overlay_keyboard_test_thread, spec)) { pthread_detach(t); return; }
        free(spec);
    }
    const char *text = getenv("VXRT_KEYBOARD_TEXT");
    if (!text || !*text) text = overlay_kbd.offered[0] ? overlay_kbd.offered : "Dragonborn";
    vx_xrizer_guest_keyboard_complete(text, 1);
}
static void overlay_keyboard_hide(void) {
    pthread_mutex_lock(&overlay_kbd.lock);
    int was_open = overlay_kbd.open;
    overlay_kbd.open = 0; overlay_kbd.next = overlay_kbd.count = 0;
    pthread_mutex_unlock(&overlay_kbd.lock);
    if (was_open && overlay_kbd_hide_hook) overlay_kbd_hide_hook(overlay_kbd_hook_context);
}
// Writes the next queued keyboard event in the Windows VREvent_t layout (data at byte 16); returns 0 when none is due.
static int overlay_keyboard_event(void *event, uint32_t size, int to_system) {
    int got = 0;
    pthread_mutex_lock(&overlay_kbd.lock);
    if (event && size >= 32 && overlay_kbd.next < overlay_kbd.count && overlay_kbd.to_system == to_system) {
        uint32_t type = overlay_kbd.types[overlay_kbd.next], device = 0xffffffffu;
        memset(event, 0, size < 64 ? size : 64);
        memcpy(event, &type, 4); memcpy((char *)event + 4, &device, 4);
        memcpy((char *)event + 24, &overlay_kbd.user, 8);        // VREvent_Keyboard_t: cNewInput[8] at 16, uUserValue at 24
        overlay_kbd.next++; got = 1;
        vx_log("xrizer_guest_bridge: keyboard event %u delivered (user value %llu)", type, (unsigned long long)overlay_kbd.user);
    }
    pthread_mutex_unlock(&overlay_kbd.lock);
    return got;
}
static void overlay_note(unsigned slot) {   // the first call of each method is logged (which methods a game uses)
    if (!overlay_seen[slot]) { overlay_seen[slot] = 1; vx_log("xrizer_guest_bridge: IVROverlay_018::%s (slot %u) called", overlay_names[slot], slot); }
}
typedef int32_t (*overlay_native_0_fn)(void *, void *, void *);
static WINAPI int32_t overlay_0(guest_object *self, void * a0, void * a1) { // FindOverlay
    require(self == &overlay); overlay_note(0); overlay_native_0_fn fn = (overlay_native_0_fn)native_table(self)[0]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_1_fn)(void *, void *, void *, void *);
static WINAPI int32_t overlay_1(guest_object *self, void * a0, void * a1, void * a2) { // CreateOverlay
    require(self == &overlay); overlay_note(1); overlay_native_1_fn fn = (overlay_native_1_fn)native_table(self)[1]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_2_fn)(void *, uint64_t);
static WINAPI int32_t overlay_2(guest_object *self, uint64_t a0) { // DestroyOverlay
    require(self == &overlay); overlay_note(2); overlay_native_2_fn fn = (overlay_native_2_fn)native_table(self)[2]; (void)fn;
    return fn(self->native, a0);
}
typedef int32_t (*overlay_native_3_fn)(void *, uint64_t);
static WINAPI int32_t overlay_3(guest_object *self, uint64_t a0) { // SetHighQualityOverlay
    require(self == &overlay); overlay_note(3); overlay_native_3_fn fn = (overlay_native_3_fn)native_table(self)[3]; (void)fn;
    return fn(self->native, a0);
}
typedef uint64_t (*overlay_native_4_fn)(void *);
static WINAPI uint64_t overlay_4(guest_object *self) { // GetHighQualityOverlay
    require(self == &overlay); overlay_note(4); overlay_native_4_fn fn = (overlay_native_4_fn)native_table(self)[4]; (void)fn;
    return fn(self->native);
}
typedef uint32_t (*overlay_native_5_fn)(void *, uint64_t, void *, uint32_t, void *);
static WINAPI uint32_t overlay_5(guest_object *self, uint64_t a0, void * a1, uint32_t a2, void * a3) { // GetOverlayKey
    require(self == &overlay); overlay_note(5); overlay_native_5_fn fn = (overlay_native_5_fn)native_table(self)[5]; (void)fn;
    return 0;
}
typedef uint32_t (*overlay_native_6_fn)(void *, uint64_t, void *, uint32_t, void *);
static WINAPI uint32_t overlay_6(guest_object *self, uint64_t a0, void * a1, uint32_t a2, void * a3) { // GetOverlayName
    require(self == &overlay); overlay_note(6); overlay_native_6_fn fn = (overlay_native_6_fn)native_table(self)[6]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_7_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_7(guest_object *self, uint64_t a0, void * a1) { // SetOverlayName
    require(self == &overlay); overlay_note(7); overlay_native_7_fn fn = (overlay_native_7_fn)native_table(self)[7]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_8_fn)(void *, uint64_t, void *, uint32_t, void *, void *);
static WINAPI int32_t overlay_8(guest_object *self, uint64_t a0, void * a1, uint32_t a2, void * a3, void * a4) { // GetOverlayImageData
    require(self == &overlay); overlay_note(8); overlay_native_8_fn fn = (overlay_native_8_fn)native_table(self)[8]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef void * (*overlay_native_9_fn)(void *, int32_t);
static WINAPI void * overlay_9(guest_object *self, int32_t a0) { // GetOverlayErrorNameFromEnum
    require(self == &overlay); overlay_note(9); overlay_native_9_fn fn = (overlay_native_9_fn)native_table(self)[9]; (void)fn;
    return fn(self->native, a0);
}
typedef int32_t (*overlay_native_10_fn)(void *, uint64_t, uint32_t);
static WINAPI int32_t overlay_10(guest_object *self, uint64_t a0, uint32_t a1) { // SetOverlayRenderingPid
    require(self == &overlay); overlay_note(10); overlay_native_10_fn fn = (overlay_native_10_fn)native_table(self)[10]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef uint32_t (*overlay_native_11_fn)(void *, uint64_t);
static WINAPI uint32_t overlay_11(guest_object *self, uint64_t a0) { // GetOverlayRenderingPid
    require(self == &overlay); overlay_note(11); overlay_native_11_fn fn = (overlay_native_11_fn)native_table(self)[11]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_12_fn)(void *, uint64_t, int32_t, uint8_t);
static WINAPI int32_t overlay_12(guest_object *self, uint64_t a0, int32_t a1, uint8_t a2) { // SetOverlayFlag
    require(self == &overlay); overlay_note(12); overlay_native_12_fn fn = (overlay_native_12_fn)native_table(self)[12]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_13_fn)(void *, uint64_t, int32_t, void *);
static WINAPI int32_t overlay_13(guest_object *self, uint64_t a0, int32_t a1, void * a2) { // GetOverlayFlag
    require(self == &overlay); overlay_note(13); overlay_native_13_fn fn = (overlay_native_13_fn)native_table(self)[13]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_14_fn)(void *, uint64_t, float, float, float);
static WINAPI int32_t overlay_14(guest_object *self, uint64_t a0, float a1, float a2, float a3) { // SetOverlayColor
    require(self == &overlay); overlay_note(14); overlay_native_14_fn fn = (overlay_native_14_fn)native_table(self)[14]; (void)fn;
    return fn(self->native, a0, a1, a2, a3);
}
typedef int32_t (*overlay_native_15_fn)(void *, uint64_t, void *, void *, void *);
static WINAPI int32_t overlay_15(guest_object *self, uint64_t a0, void * a1, void * a2, void * a3) { // GetOverlayColor
    require(self == &overlay); overlay_note(15); overlay_native_15_fn fn = (overlay_native_15_fn)native_table(self)[15]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_16_fn)(void *, uint64_t, float);
static WINAPI int32_t overlay_16(guest_object *self, uint64_t a0, float a1) { // SetOverlayAlpha
    require(self == &overlay); overlay_note(16); overlay_native_16_fn fn = (overlay_native_16_fn)native_table(self)[16]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_17_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_17(guest_object *self, uint64_t a0, void * a1) { // GetOverlayAlpha
    require(self == &overlay); overlay_note(17); overlay_native_17_fn fn = (overlay_native_17_fn)native_table(self)[17]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_18_fn)(void *, uint64_t, float);
static WINAPI int32_t overlay_18(guest_object *self, uint64_t a0, float a1) { // SetOverlayTexelAspect
    require(self == &overlay); overlay_note(18); overlay_native_18_fn fn = (overlay_native_18_fn)native_table(self)[18]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_19_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_19(guest_object *self, uint64_t a0, void * a1) { // GetOverlayTexelAspect
    require(self == &overlay); overlay_note(19); overlay_native_19_fn fn = (overlay_native_19_fn)native_table(self)[19]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_20_fn)(void *, uint64_t, uint32_t);
static WINAPI int32_t overlay_20(guest_object *self, uint64_t a0, uint32_t a1) { // SetOverlaySortOrder
    require(self == &overlay); overlay_note(20); overlay_native_20_fn fn = (overlay_native_20_fn)native_table(self)[20]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_21_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_21(guest_object *self, uint64_t a0, void * a1) { // GetOverlaySortOrder
    require(self == &overlay); overlay_note(21); overlay_native_21_fn fn = (overlay_native_21_fn)native_table(self)[21]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_22_fn)(void *, uint64_t, float);
static WINAPI int32_t overlay_22(guest_object *self, uint64_t a0, float a1) { // SetOverlayWidthInMeters
    require(self == &overlay); overlay_note(22); overlay_native_22_fn fn = (overlay_native_22_fn)native_table(self)[22]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_23_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_23(guest_object *self, uint64_t a0, void * a1) { // GetOverlayWidthInMeters
    require(self == &overlay); overlay_note(23); overlay_native_23_fn fn = (overlay_native_23_fn)native_table(self)[23]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_24_fn)(void *, uint64_t, float, float);
static WINAPI int32_t overlay_24(guest_object *self, uint64_t a0, float a1, float a2) { // SetOverlayAutoCurveDistanceRangeInMeters
    require(self == &overlay); overlay_note(24); overlay_native_24_fn fn = (overlay_native_24_fn)native_table(self)[24]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_25_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_25(guest_object *self, uint64_t a0, void * a1, void * a2) { // GetOverlayAutoCurveDistanceRangeInMeters
    require(self == &overlay); overlay_note(25); overlay_native_25_fn fn = (overlay_native_25_fn)native_table(self)[25]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_26_fn)(void *, uint64_t, int32_t);
static WINAPI int32_t overlay_26(guest_object *self, uint64_t a0, int32_t a1) { // SetOverlayTextureColorSpace
    require(self == &overlay); overlay_note(26); overlay_native_26_fn fn = (overlay_native_26_fn)native_table(self)[26]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_27_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_27(guest_object *self, uint64_t a0, void * a1) { // GetOverlayTextureColorSpace
    require(self == &overlay); overlay_note(27); overlay_native_27_fn fn = (overlay_native_27_fn)native_table(self)[27]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_28_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_28(guest_object *self, uint64_t a0, void * a1) { // SetOverlayTextureBounds
    require(self == &overlay); overlay_note(28); overlay_native_28_fn fn = (overlay_native_28_fn)native_table(self)[28]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_29_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_29(guest_object *self, uint64_t a0, void * a1) { // GetOverlayTextureBounds
    require(self == &overlay); overlay_note(29); overlay_native_29_fn fn = (overlay_native_29_fn)native_table(self)[29]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef uint32_t (*overlay_native_30_fn)(void *, uint64_t, void *, uint32_t, void *, void *);
static WINAPI uint32_t overlay_30(guest_object *self, uint64_t a0, void * a1, uint32_t a2, void * a3, void * a4) { // GetOverlayRenderModel
    require(self == &overlay); overlay_note(30); overlay_native_30_fn fn = (overlay_native_30_fn)native_table(self)[30]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_31_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_31(guest_object *self, uint64_t a0, void * a1, void * a2) { // SetOverlayRenderModel
    require(self == &overlay); overlay_note(31); overlay_native_31_fn fn = (overlay_native_31_fn)native_table(self)[31]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_32_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_32(guest_object *self, uint64_t a0, void * a1) { // GetOverlayTransformType
    require(self == &overlay); overlay_note(32); overlay_native_32_fn fn = (overlay_native_32_fn)native_table(self)[32]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_33_fn)(void *, uint64_t, int32_t, void *);
static WINAPI int32_t overlay_33(guest_object *self, uint64_t a0, int32_t a1, void * a2) { // SetOverlayTransformAbsolute
    require(self == &overlay); overlay_note(33); overlay_native_33_fn fn = (overlay_native_33_fn)native_table(self)[33]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_34_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_34(guest_object *self, uint64_t a0, void * a1, void * a2) { // GetOverlayTransformAbsolute
    require(self == &overlay); overlay_note(34); overlay_native_34_fn fn = (overlay_native_34_fn)native_table(self)[34]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_35_fn)(void *, uint64_t, uint32_t, void *);
static WINAPI int32_t overlay_35(guest_object *self, uint64_t a0, uint32_t a1, void * a2) { // SetOverlayTransformTrackedDeviceRelative
    require(self == &overlay); overlay_note(35); overlay_native_35_fn fn = (overlay_native_35_fn)native_table(self)[35]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_36_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_36(guest_object *self, uint64_t a0, void * a1, void * a2) { // GetOverlayTransformTrackedDeviceRelative
    require(self == &overlay); overlay_note(36); overlay_native_36_fn fn = (overlay_native_36_fn)native_table(self)[36]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_37_fn)(void *, uint64_t, uint32_t, void *);
static WINAPI int32_t overlay_37(guest_object *self, uint64_t a0, uint32_t a1, void * a2) { // SetOverlayTransformTrackedDeviceComponent
    require(self == &overlay); overlay_note(37); overlay_native_37_fn fn = (overlay_native_37_fn)native_table(self)[37]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_38_fn)(void *, uint64_t, void *, void *, uint32_t);
static WINAPI int32_t overlay_38(guest_object *self, uint64_t a0, void * a1, void * a2, uint32_t a3) { // GetOverlayTransformTrackedDeviceComponent
    require(self == &overlay); overlay_note(38); overlay_native_38_fn fn = (overlay_native_38_fn)native_table(self)[38]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_39_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_39(guest_object *self, uint64_t a0, void * a1, void * a2) { // GetOverlayTransformOverlayRelative
    require(self == &overlay); overlay_note(39); overlay_native_39_fn fn = (overlay_native_39_fn)native_table(self)[39]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_40_fn)(void *, uint64_t, uint64_t, void *);
static WINAPI int32_t overlay_40(guest_object *self, uint64_t a0, uint64_t a1, void * a2) { // SetOverlayTransformOverlayRelative
    require(self == &overlay); overlay_note(40); overlay_native_40_fn fn = (overlay_native_40_fn)native_table(self)[40]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef int32_t (*overlay_native_41_fn)(void *, uint64_t);
static WINAPI int32_t overlay_41(guest_object *self, uint64_t a0) { // ShowOverlay
    require(self == &overlay); overlay_note(41); overlay_native_41_fn fn = (overlay_native_41_fn)native_table(self)[41]; (void)fn;
    return fn(self->native, a0);
}
typedef int32_t (*overlay_native_42_fn)(void *, uint64_t);
static WINAPI int32_t overlay_42(guest_object *self, uint64_t a0) { // HideOverlay
    require(self == &overlay); overlay_note(42); overlay_native_42_fn fn = (overlay_native_42_fn)native_table(self)[42]; (void)fn;
    return fn(self->native, a0);
}
typedef uint8_t (*overlay_native_43_fn)(void *, uint64_t);
static WINAPI uint8_t overlay_43(guest_object *self, uint64_t a0) { // IsOverlayVisible
    require(self == &overlay); overlay_note(43); overlay_native_43_fn fn = (overlay_native_43_fn)native_table(self)[43]; (void)fn;
    return fn(self->native, a0);
}
typedef int32_t (*overlay_native_44_fn)(void *, uint64_t, int32_t, overlay_vec2, void *);
static WINAPI int32_t overlay_44(guest_object *self, uint64_t a0, int32_t a1, overlay_vec2 a2, void * a3) { // GetTransformForOverlayCoordinates
    require(self == &overlay); overlay_note(44); overlay_native_44_fn fn = (overlay_native_44_fn)native_table(self)[44]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef uint8_t (*overlay_native_45_fn)(void *, uint64_t, void *, uint32_t);
static WINAPI uint8_t overlay_45(guest_object *self, uint64_t a0, void * a1, uint32_t a2) { // PollNextOverlayEvent
    require(self == &overlay); overlay_note(45); overlay_native_45_fn fn = (overlay_native_45_fn)native_table(self)[45]; (void)fn;
    if (overlay_keyboard_event(a1, a2, 0)) return 1;
    _Alignas(8) unsigned char ne[64] = {0};
    uint8_t r = fn(self->native, a0, a1 ? ne : NULL, a1 ? (a2 < sizeof ne ? a2 : (uint32_t)sizeof ne) : 0);   // xrizer's events use the native pack(4) layout
    if (r && a1 && a2 >= 20) { memcpy(a1, ne, 12); memcpy((char *)a1 + 16, ne + 12, 4); }
    return r;
}
typedef int32_t (*overlay_native_46_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_46(guest_object *self, uint64_t a0, void * a1) { // GetOverlayInputMethod
    require(self == &overlay); overlay_note(46); overlay_native_46_fn fn = (overlay_native_46_fn)native_table(self)[46]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_47_fn)(void *, uint64_t, int32_t);
static WINAPI int32_t overlay_47(guest_object *self, uint64_t a0, int32_t a1) { // SetOverlayInputMethod
    require(self == &overlay); overlay_note(47); overlay_native_47_fn fn = (overlay_native_47_fn)native_table(self)[47]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_48_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_48(guest_object *self, uint64_t a0, void * a1) { // GetOverlayMouseScale
    require(self == &overlay); overlay_note(48); overlay_native_48_fn fn = (overlay_native_48_fn)native_table(self)[48]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_49_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_49(guest_object *self, uint64_t a0, void * a1) { // SetOverlayMouseScale
    require(self == &overlay); overlay_note(49); overlay_native_49_fn fn = (overlay_native_49_fn)native_table(self)[49]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef uint8_t (*overlay_native_50_fn)(void *, uint64_t, void *, void *);
static WINAPI uint8_t overlay_50(guest_object *self, uint64_t a0, void * a1, void * a2) { // ComputeOverlayIntersection
    require(self == &overlay); overlay_note(50); overlay_native_50_fn fn = (overlay_native_50_fn)native_table(self)[50]; (void)fn;
    return fn(self->native, a0, a1, a2);
}
typedef uint8_t (*overlay_native_51_fn)(void *, uint64_t);
static WINAPI uint8_t overlay_51(guest_object *self, uint64_t a0) { // IsHoverTargetOverlay
    require(self == &overlay); overlay_note(51); overlay_native_51_fn fn = (overlay_native_51_fn)native_table(self)[51]; (void)fn;
    return 0;
}
typedef uint64_t (*overlay_native_52_fn)(void *);
static WINAPI uint64_t overlay_52(guest_object *self) { // GetGamepadFocusOverlay
    require(self == &overlay); overlay_note(52); overlay_native_52_fn fn = (overlay_native_52_fn)native_table(self)[52]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_53_fn)(void *, uint64_t);
static WINAPI int32_t overlay_53(guest_object *self, uint64_t a0) { // SetGamepadFocusOverlay
    require(self == &overlay); overlay_note(53); overlay_native_53_fn fn = (overlay_native_53_fn)native_table(self)[53]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_54_fn)(void *, int32_t, uint64_t, uint64_t);
static WINAPI int32_t overlay_54(guest_object *self, int32_t a0, uint64_t a1, uint64_t a2) { // SetOverlayNeighbor
    require(self == &overlay); overlay_note(54); overlay_native_54_fn fn = (overlay_native_54_fn)native_table(self)[54]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_55_fn)(void *, int32_t, uint64_t);
static WINAPI int32_t overlay_55(guest_object *self, int32_t a0, uint64_t a1) { // MoveGamepadFocusToNeighbor
    require(self == &overlay); overlay_note(55); overlay_native_55_fn fn = (overlay_native_55_fn)native_table(self)[55]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_56_fn)(void *, uint64_t, int32_t, void *, float);
static WINAPI int32_t overlay_56(guest_object *self, uint64_t a0, int32_t a1, void * a2, float a3) { // SetOverlayDualAnalogTransform
    require(self == &overlay); overlay_note(56); overlay_native_56_fn fn = (overlay_native_56_fn)native_table(self)[56]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_57_fn)(void *, uint64_t, int32_t, void *, void *);
static WINAPI int32_t overlay_57(guest_object *self, uint64_t a0, int32_t a1, void * a2, void * a3) { // GetOverlayDualAnalogTransform
    require(self == &overlay); overlay_note(57); overlay_native_57_fn fn = (overlay_native_57_fn)native_table(self)[57]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_58_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_58(guest_object *self, uint64_t a0, void * a1) { // SetOverlayTexture
    require(self == &overlay); overlay_note(58); overlay_native_58_fn fn = (overlay_native_58_fn)native_table(self)[58]; (void)fn;
    return fn(self->native, a0, a1);
}
typedef int32_t (*overlay_native_59_fn)(void *, uint64_t);
static WINAPI int32_t overlay_59(guest_object *self, uint64_t a0) { // ClearOverlayTexture
    require(self == &overlay); overlay_note(59); overlay_native_59_fn fn = (overlay_native_59_fn)native_table(self)[59]; (void)fn;
    return fn(self->native, a0);
}
typedef int32_t (*overlay_native_60_fn)(void *, uint64_t, void *, uint32_t, uint32_t, uint32_t);
static WINAPI int32_t overlay_60(guest_object *self, uint64_t a0, void * a1, uint32_t a2, uint32_t a3, uint32_t a4) { // SetOverlayRaw
    require(self == &overlay); overlay_note(60); overlay_native_60_fn fn = (overlay_native_60_fn)native_table(self)[60]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_61_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_61(guest_object *self, uint64_t a0, void * a1) { // SetOverlayFromFile
    require(self == &overlay); overlay_note(61); overlay_native_61_fn fn = (overlay_native_61_fn)native_table(self)[61]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_62_fn)(void *, uint64_t, void *, void *, void *, void *, void *, void *, void *, void *);
static WINAPI int32_t overlay_62(guest_object *self, uint64_t a0, void * a1, void * a2, void * a3, void * a4, void * a5, void * a6, void * a7, void * a8) { // GetOverlayTexture
    require(self == &overlay); overlay_note(62); overlay_native_62_fn fn = (overlay_native_62_fn)native_table(self)[62]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_63_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_63(guest_object *self, uint64_t a0, void * a1) { // ReleaseNativeOverlayHandle
    require(self == &overlay); overlay_note(63); overlay_native_63_fn fn = (overlay_native_63_fn)native_table(self)[63]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_64_fn)(void *, uint64_t, void *, void *);
static WINAPI int32_t overlay_64(guest_object *self, uint64_t a0, void * a1, void * a2) { // GetOverlayTextureSize
    require(self == &overlay); overlay_note(64); overlay_native_64_fn fn = (overlay_native_64_fn)native_table(self)[64]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_65_fn)(void *, void *, void *, void *, void *);
static WINAPI int32_t overlay_65(guest_object *self, void * a0, void * a1, void * a2, void * a3) { // CreateDashboardOverlay
    require(self == &overlay); overlay_note(65); overlay_native_65_fn fn = (overlay_native_65_fn)native_table(self)[65]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef uint8_t (*overlay_native_66_fn)(void *);
static WINAPI uint8_t overlay_66(guest_object *self) { // IsDashboardVisible
    require(self == &overlay); overlay_note(66); overlay_native_66_fn fn = (overlay_native_66_fn)native_table(self)[66]; (void)fn;
    return fn(self->native);
}
typedef uint8_t (*overlay_native_67_fn)(void *, uint64_t);
static WINAPI uint8_t overlay_67(guest_object *self, uint64_t a0) { // IsActiveDashboardOverlay
    require(self == &overlay); overlay_note(67); overlay_native_67_fn fn = (overlay_native_67_fn)native_table(self)[67]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_68_fn)(void *, uint64_t, uint32_t);
static WINAPI int32_t overlay_68(guest_object *self, uint64_t a0, uint32_t a1) { // SetDashboardOverlaySceneProcess
    require(self == &overlay); overlay_note(68); overlay_native_68_fn fn = (overlay_native_68_fn)native_table(self)[68]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_69_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_69(guest_object *self, uint64_t a0, void * a1) { // GetDashboardOverlaySceneProcess
    require(self == &overlay); overlay_note(69); overlay_native_69_fn fn = (overlay_native_69_fn)native_table(self)[69]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef void (*overlay_native_70_fn)(void *, void *);
static WINAPI void overlay_70(guest_object *self, void * a0) { // ShowDashboard
    require(self == &overlay); overlay_note(70); overlay_native_70_fn fn = (overlay_native_70_fn)native_table(self)[70]; (void)fn;
    return;
}
typedef uint32_t (*overlay_native_71_fn)(void *);
static WINAPI uint32_t overlay_71(guest_object *self) { // GetPrimaryDashboardDevice
    require(self == &overlay); overlay_note(71); overlay_native_71_fn fn = (overlay_native_71_fn)native_table(self)[71]; (void)fn;
    return 0;
}
typedef int32_t (*overlay_native_72_fn)(void *, int32_t, int32_t, void *, uint32_t, void *, uint8_t, uint64_t);
static WINAPI int32_t overlay_72(guest_object *self, int32_t a0, int32_t a1, void * a2, uint32_t a3, void * a4, uint8_t a5, uint64_t a6) { // ShowKeyboard
    require(self == &overlay); overlay_note(72); overlay_native_72_fn fn = (overlay_native_72_fn)native_table(self)[72]; (void)fn;
    overlay_keyboard_show((const char *)a2, (const char *)a4, a3, a1, a6, 1, "IVROverlay_018::ShowKeyboard"); return 0;
}
typedef int32_t (*overlay_native_73_fn)(void *, uint64_t, int32_t, int32_t, void *, uint32_t, void *, uint8_t, uint64_t);
static WINAPI int32_t overlay_73(guest_object *self, uint64_t a0, int32_t a1, int32_t a2, void * a3, uint32_t a4, void * a5, uint8_t a6, uint64_t a7) { // ShowKeyboardForOverlay
    require(self == &overlay); overlay_note(73); overlay_native_73_fn fn = (overlay_native_73_fn)native_table(self)[73]; (void)fn;
    overlay_keyboard_show((const char *)a3, (const char *)a5, a4, a2, a7, 0, "IVROverlay_018::ShowKeyboardForOverlay"); return 0;
}
typedef uint32_t (*overlay_native_74_fn)(void *, void *, uint32_t);
static WINAPI uint32_t overlay_74(guest_object *self, void * a0, uint32_t a1) { // GetKeyboardText
    require(self == &overlay); overlay_note(74); overlay_native_74_fn fn = (overlay_native_74_fn)native_table(self)[74]; (void)fn;
    pthread_mutex_lock(&overlay_kbd.lock);
    uint32_t n = (uint32_t)strlen(overlay_kbd.text);
    if (a0 && a1) { uint32_t c = n < a1 - 1 ? n : a1 - 1; memcpy(a0, overlay_kbd.text, c); ((char *)a0)[c] = 0; }
    pthread_mutex_unlock(&overlay_kbd.lock);
    return n;
}
typedef void (*overlay_native_75_fn)(void *);
static WINAPI void overlay_75(guest_object *self) { // HideKeyboard
    require(self == &overlay); overlay_note(75); overlay_native_75_fn fn = (overlay_native_75_fn)native_table(self)[75]; (void)fn;
    overlay_keyboard_hide();
}
typedef void (*overlay_native_76_fn)(void *, int32_t, void *);
static WINAPI void overlay_76(guest_object *self, int32_t a0, void * a1) { // SetKeyboardTransformAbsolute
    require(self == &overlay); overlay_note(76); overlay_native_76_fn fn = (overlay_native_76_fn)native_table(self)[76]; (void)fn;
    return;
}
typedef void (*overlay_native_77_fn)(void *, uint64_t, overlay_rect2);
static WINAPI void overlay_77(guest_object *self, uint64_t a0, overlay_rect2 a1) { // SetKeyboardPositionForOverlay
    require(self == &overlay); overlay_note(77); overlay_native_77_fn fn = (overlay_native_77_fn)native_table(self)[77]; (void)fn;
    return;
}
typedef int32_t (*overlay_native_78_fn)(void *, uint64_t, void *, uint32_t, uint32_t);
static WINAPI int32_t overlay_78(guest_object *self, uint64_t a0, void * a1, uint32_t a2, uint32_t a3) { // SetOverlayIntersectionMask
    require(self == &overlay); overlay_note(78); overlay_native_78_fn fn = (overlay_native_78_fn)native_table(self)[78]; (void)fn;
    return fn(self->native, a0, a1, a2, a3);
}
typedef int32_t (*overlay_native_79_fn)(void *, uint64_t, void *);
static WINAPI int32_t overlay_79(guest_object *self, uint64_t a0, void * a1) { // GetOverlayFlags
    require(self == &overlay); overlay_note(79); overlay_native_79_fn fn = (overlay_native_79_fn)native_table(self)[79]; (void)fn;
    return 23;   /* RequestFailed: xrizer's method is todo!() */
}
typedef int32_t (*overlay_native_80_fn)(void *, void *, void *, void *, void *, void *, void *);
static WINAPI int32_t overlay_80(guest_object *self, void * a0, void * a1, void * a2, void * a3, void * a4, void * a5) { // ShowMessageOverlay
    require(self == &overlay); overlay_note(80); overlay_native_80_fn fn = (overlay_native_80_fn)native_table(self)[80]; (void)fn;
    return 5;   /* RequestFailed: xrizer's method is todo!() */
}
typedef void (*overlay_native_81_fn)(void *);
static WINAPI void overlay_81(guest_object *self) { // CloseMessageOverlay
    require(self == &overlay); overlay_note(81); overlay_native_81_fn fn = (overlay_native_81_fn)native_table(self)[81]; (void)fn;
    return;
}
static void overlay_install(void) {
    for (unsigned i = 0; i < 82; i++) overlay_table[i] = NULL;
    overlay_table[0] = overlay_0;
    overlay_table[1] = overlay_1;
    overlay_table[2] = overlay_2;
    overlay_table[3] = overlay_3;
    overlay_table[4] = overlay_4;
    overlay_table[5] = overlay_5;
    overlay_table[6] = overlay_6;
    overlay_table[7] = overlay_7;
    overlay_table[8] = overlay_8;
    overlay_table[9] = overlay_9;
    overlay_table[10] = overlay_10;
    overlay_table[11] = overlay_11;
    overlay_table[12] = overlay_12;
    overlay_table[13] = overlay_13;
    overlay_table[14] = overlay_14;
    overlay_table[15] = overlay_15;
    overlay_table[16] = overlay_16;
    overlay_table[17] = overlay_17;
    overlay_table[18] = overlay_18;
    overlay_table[19] = overlay_19;
    overlay_table[20] = overlay_20;
    overlay_table[21] = overlay_21;
    overlay_table[22] = overlay_22;
    overlay_table[23] = overlay_23;
    overlay_table[24] = overlay_24;
    overlay_table[25] = overlay_25;
    overlay_table[26] = overlay_26;
    overlay_table[27] = overlay_27;
    overlay_table[28] = overlay_28;
    overlay_table[29] = overlay_29;
    overlay_table[30] = overlay_30;
    overlay_table[31] = overlay_31;
    overlay_table[32] = overlay_32;
    overlay_table[33] = overlay_33;
    overlay_table[34] = overlay_34;
    overlay_table[35] = overlay_35;
    overlay_table[36] = overlay_36;
    overlay_table[37] = overlay_37;
    overlay_table[38] = overlay_38;
    overlay_table[39] = overlay_39;
    overlay_table[40] = overlay_40;
    overlay_table[41] = overlay_41;
    overlay_table[42] = overlay_42;
    overlay_table[43] = overlay_43;
    overlay_table[44] = overlay_44;
    overlay_table[45] = overlay_45;
    overlay_table[46] = overlay_46;
    overlay_table[47] = overlay_47;
    overlay_table[48] = overlay_48;
    overlay_table[49] = overlay_49;
    overlay_table[50] = overlay_50;
    overlay_table[51] = overlay_51;
    overlay_table[52] = overlay_52;
    overlay_table[53] = overlay_53;
    overlay_table[54] = overlay_54;
    overlay_table[55] = overlay_55;
    overlay_table[56] = overlay_56;
    overlay_table[57] = overlay_57;
    overlay_table[58] = overlay_58;
    overlay_table[59] = overlay_59;
    overlay_table[60] = overlay_60;
    overlay_table[61] = overlay_61;
    overlay_table[62] = overlay_62;
    overlay_table[63] = overlay_63;
    overlay_table[64] = overlay_64;
    overlay_table[65] = overlay_65;
    overlay_table[66] = overlay_66;
    overlay_table[67] = overlay_67;
    overlay_table[68] = overlay_68;
    overlay_table[69] = overlay_69;
    overlay_table[70] = overlay_70;
    overlay_table[71] = overlay_71;
    overlay_table[72] = overlay_72;
    overlay_table[73] = overlay_73;
    overlay_table[74] = overlay_74;
    overlay_table[75] = overlay_75;
    overlay_table[76] = overlay_76;
    overlay_table[77] = overlay_77;
    overlay_table[78] = overlay_78;
    overlay_table[79] = overlay_79;
    overlay_table[80] = overlay_80;
    overlay_table[81] = overlay_81;
}
// RenderModel_t / RenderModel_TextureMap_t are `pack(8)` on Windows and `pack(4)` on Apple, so their pointers sit at different
// offsets: xrizer's (native) struct is copied into a Windows-layout one for the guest, the vertex/index/texel arrays stay where
// xrizer made them, and the free calls hand the native struct back. A small table maps one to the other.
typedef struct { const void *vertices; uint32_t vertex_count; const void *indices; uint32_t triangle_count; int32_t texture; } guest_render_model;
typedef struct { uint16_t width, height; const void *texels; int32_t format; uint16_t mip_levels; } guest_texture_map;
#pragma pack(push, 4)
typedef struct { const void *vertices; uint32_t vertex_count; const void *indices; uint32_t triangle_count; int32_t texture; } native_render_model;
typedef struct { uint16_t width, height; const void *texels; int32_t format; uint16_t mip_levels; } native_texture_map;
#pragma pack(pop)
_Static_assert(sizeof(guest_render_model) == 32 && sizeof(native_render_model) == 28, "RenderModel_t");
_Static_assert(sizeof(guest_texture_map) == 24 && sizeof(native_texture_map) == 20, "RenderModel_TextureMap_t");
static struct { void *guest, *native; int texture; } rm_map[256];
static pthread_mutex_t rm_lock = PTHREAD_MUTEX_INITIALIZER;
static void *rm_wrap(void *native, int texture) {
    void *g = calloc(1, texture ? sizeof(guest_texture_map) : sizeof(guest_render_model));
    if (texture) { const native_texture_map *n = native; guest_texture_map *w = g; w->width = n->width; w->height = n->height; w->texels = n->texels; w->format = n->format; w->mip_levels = n->mip_levels; }
    else { const native_render_model *n = native; guest_render_model *w = g;
           w->vertices = n->vertices; w->vertex_count = n->vertex_count; w->indices = n->indices; w->triangle_count = n->triangle_count; w->texture = n->texture; }
    pthread_mutex_lock(&rm_lock);
    int i = 0; while (i < 256 && rm_map[i].guest) i++;
    if (i < 256) { rm_map[i].guest = g; rm_map[i].native = native; rm_map[i].texture = texture; }
    else vx_log("xrizer_guest_bridge: IVRRenderModels: more than 256 models/textures alive; one is not freed");
    pthread_mutex_unlock(&rm_lock);
    return g;
}
static void rm_free(void *guest, int texture, void (*native_free)(void *, void *)) {
    void *native = NULL;
    pthread_mutex_lock(&rm_lock);
    for (int i = 0; i < 256; i++) if (rm_map[i].guest == guest && rm_map[i].texture == texture) { native = rm_map[i].native; rm_map[i].guest = NULL; break; }
    pthread_mutex_unlock(&rm_lock);
    if (!native) { vx_log("xrizer_guest_bridge: IVRRenderModels: Free of an unknown %s %p ignored", texture ? "texture" : "model", guest); return; }
    native_free(rendermodels_object.native, native);
    free(guest);
}
static void controller_state_to_native(native_controller_state *n, const guest_controller_state *g) {
    n->packet = g->packet; n->pressed = g->pressed; n->touched = g->touched; memcpy(n->axis, g->axis, sizeof n->axis);
}
// ---- IVRRenderModels_005 (openvr 1.0.9 class IVRRenderModels): xrizer's own interface, one typed forwarder per slot (18 slots) ----
static const char *const rendermodels_names[18] = {"LoadRenderModel_Async", "FreeRenderModel", "LoadTexture_Async", "FreeTexture", "LoadTextureD3D11_Async", "LoadIntoTextureD3D11_Async", "FreeTextureD3D11", "GetRenderModelName", "GetRenderModelCount", "GetComponentCount", "GetComponentName", "GetComponentButtonMask", "GetComponentRenderModelName", "GetComponentState", "RenderModelHasComponent", "GetRenderModelThumbnailURL", "GetRenderModelOriginalPath", "GetRenderModelErrorNameFromEnum"};
static uint8_t rendermodels_seen[18];
static void rendermodels_note(unsigned slot) {   // the first call of each method is logged
    if (!rendermodels_seen[slot]) { rendermodels_seen[slot] = 1; vx_log("xrizer_guest_bridge: IVRRenderModels_005::%s (slot %u) called", rendermodels_names[slot], slot); }
}
static void rendermodels_result(unsigned slot, uint64_t value) {   // what xrizer answered the first time
    static uint8_t shown[18]; if (!shown[slot]) { shown[slot] = 1; vx_log("xrizer_guest_bridge: IVRRenderModels_005::%s returned %llu (%#llx)", rendermodels_names[slot], (unsigned long long)value, (unsigned long long)value); }
}
typedef int32_t (*rendermodels_native_0_fn)(void *, void *, void *);
static WINAPI int32_t rendermodels_0(guest_object *self, void * a0, void * a1) { // LoadRenderModel_Async
    require(self == &rendermodels_object); rendermodels_note(0); rendermodels_native_0_fn fn = (rendermodels_native_0_fn)native_table(self)[0]; (void)fn;
    void *np = NULL; int32_t r = fn(self->native, a0, &np);
    if (np) *(void **)a1 = rm_wrap(np, 0);
    rendermodels_result(0, (uint64_t)(uint32_t)r);
    return r;
}
typedef void (*rendermodels_native_1_fn)(void *, void *);
static WINAPI void rendermodels_1(guest_object *self, void * a0) { // FreeRenderModel
    require(self == &rendermodels_object); rendermodels_note(1); rendermodels_native_1_fn fn = (rendermodels_native_1_fn)native_table(self)[1]; (void)fn;
    rm_free(a0, 0, (void (*)(void *, void *))fn);
}
typedef int32_t (*rendermodels_native_2_fn)(void *, int32_t, void *);
static WINAPI int32_t rendermodels_2(guest_object *self, int32_t a0, void * a1) { // LoadTexture_Async
    require(self == &rendermodels_object); rendermodels_note(2); rendermodels_native_2_fn fn = (rendermodels_native_2_fn)native_table(self)[2]; (void)fn;
    void *np = NULL; int32_t r = fn(self->native, a0, &np);
    if (np) *(void **)a1 = rm_wrap(np, 1);
    rendermodels_result(2, (uint64_t)(uint32_t)r);
    return r;
}
typedef void (*rendermodels_native_3_fn)(void *, void *);
static WINAPI void rendermodels_3(guest_object *self, void * a0) { // FreeTexture
    require(self == &rendermodels_object); rendermodels_note(3); rendermodels_native_3_fn fn = (rendermodels_native_3_fn)native_table(self)[3]; (void)fn;
    rm_free(a0, 1, (void (*)(void *, void *))fn);
}
typedef int32_t (*rendermodels_native_4_fn)(void *, int32_t, void *, void *);
static WINAPI int32_t rendermodels_4(guest_object *self, int32_t a0, void * a1, void * a2) { // LoadTextureD3D11_Async
    require(self == &rendermodels_object); rendermodels_note(4); rendermodels_native_4_fn fn = (rendermodels_native_4_fn)native_table(self)[4]; (void)fn;
    int32_t r = fn(self->native, a0, a1, a2); rendermodels_result(4, (uint64_t)r); return r;
}
typedef int32_t (*rendermodels_native_5_fn)(void *, int32_t, void *);
static WINAPI int32_t rendermodels_5(guest_object *self, int32_t a0, void * a1) { // LoadIntoTextureD3D11_Async
    require(self == &rendermodels_object); rendermodels_note(5); rendermodels_native_5_fn fn = (rendermodels_native_5_fn)native_table(self)[5]; (void)fn;
    int32_t r = fn(self->native, a0, a1); rendermodels_result(5, (uint64_t)r); return r;
}
typedef void (*rendermodels_native_6_fn)(void *, void *);
static WINAPI void rendermodels_6(guest_object *self, void * a0) { // FreeTextureD3D11
    require(self == &rendermodels_object); rendermodels_note(6); rendermodels_native_6_fn fn = (rendermodels_native_6_fn)native_table(self)[6]; (void)fn;
    
}
typedef uint32_t (*rendermodels_native_7_fn)(void *, uint32_t, void *, uint32_t);
static WINAPI uint32_t rendermodels_7(guest_object *self, uint32_t a0, void * a1, uint32_t a2) { // GetRenderModelName
    require(self == &rendermodels_object); rendermodels_note(7); rendermodels_native_7_fn fn = (rendermodels_native_7_fn)native_table(self)[7]; (void)fn;
    uint32_t r = fn(self->native, a0, a1, a2); rendermodels_result(7, (uint64_t)r); return r;
}
typedef uint32_t (*rendermodels_native_8_fn)(void *);
static WINAPI uint32_t rendermodels_8(guest_object *self) { // GetRenderModelCount
    require(self == &rendermodels_object); rendermodels_note(8); rendermodels_native_8_fn fn = (rendermodels_native_8_fn)native_table(self)[8]; (void)fn;
    uint32_t r = fn(self->native); rendermodels_result(8, (uint64_t)r); return r;
}
typedef uint32_t (*rendermodels_native_9_fn)(void *, void *);
static WINAPI uint32_t rendermodels_9(guest_object *self, void * a0) { // GetComponentCount
    require(self == &rendermodels_object); rendermodels_note(9); rendermodels_native_9_fn fn = (rendermodels_native_9_fn)native_table(self)[9]; (void)fn;
    uint32_t r = fn(self->native, a0); rendermodels_result(9, (uint64_t)r); return r;
}
typedef uint32_t (*rendermodels_native_10_fn)(void *, void *, uint32_t, void *, uint32_t);
static WINAPI uint32_t rendermodels_10(guest_object *self, void * a0, uint32_t a1, void * a2, uint32_t a3) { // GetComponentName
    require(self == &rendermodels_object); rendermodels_note(10); rendermodels_native_10_fn fn = (rendermodels_native_10_fn)native_table(self)[10]; (void)fn;
    uint32_t r = fn(self->native, a0, a1, a2, a3); rendermodels_result(10, (uint64_t)r); return r;
}
typedef uint64_t (*rendermodels_native_11_fn)(void *, void *, void *);
static WINAPI uint64_t rendermodels_11(guest_object *self, void * a0, void * a1) { // GetComponentButtonMask
    require(self == &rendermodels_object); rendermodels_note(11); rendermodels_native_11_fn fn = (rendermodels_native_11_fn)native_table(self)[11]; (void)fn;
    uint64_t r = fn(self->native, a0, a1); rendermodels_result(11, (uint64_t)r); return r;
}
typedef uint32_t (*rendermodels_native_12_fn)(void *, void *, void *, void *, uint32_t);
static WINAPI uint32_t rendermodels_12(guest_object *self, void * a0, void * a1, void * a2, uint32_t a3) { // GetComponentRenderModelName
    require(self == &rendermodels_object); rendermodels_note(12); rendermodels_native_12_fn fn = (rendermodels_native_12_fn)native_table(self)[12]; (void)fn;
    uint32_t r = fn(self->native, a0, a1, a2, a3); rendermodels_result(12, (uint64_t)r); return r;
}
typedef uint8_t (*rendermodels_native_13_fn)(void *, void *, void *, void *, void *, void *);
static WINAPI uint8_t rendermodels_13(guest_object *self, void * a0, void * a1, void * a2, void * a3, void * a4) { // GetComponentState
    require(self == &rendermodels_object); rendermodels_note(13); rendermodels_native_13_fn fn = (rendermodels_native_13_fn)native_table(self)[13]; (void)fn;
    native_controller_state ns; if (a2) controller_state_to_native(&ns, (const guest_controller_state *)a2);
    uint8_t r = fn(self->native, a0, a1, a2 ? (void *)&ns : NULL, a3, a4); rendermodels_result(13, r); return r;
}
typedef uint8_t (*rendermodels_native_14_fn)(void *, void *, void *);
static WINAPI uint8_t rendermodels_14(guest_object *self, void * a0, void * a1) { // RenderModelHasComponent
    require(self == &rendermodels_object); rendermodels_note(14); rendermodels_native_14_fn fn = (rendermodels_native_14_fn)native_table(self)[14]; (void)fn;
    uint8_t r = fn(self->native, a0, a1); rendermodels_result(14, (uint64_t)r); return r;
}
typedef uint32_t (*rendermodels_native_15_fn)(void *, void *, void *, uint32_t, void *);
static WINAPI uint32_t rendermodels_15(guest_object *self, void * a0, void * a1, uint32_t a2, void * a3) { // GetRenderModelThumbnailURL
    require(self == &rendermodels_object); rendermodels_note(15); rendermodels_native_15_fn fn = (rendermodels_native_15_fn)native_table(self)[15]; (void)fn;
    if (a3) *(int32_t *)a3 = 200; /* VRRenderModelError_NotSupported */ if (a1 && a2) *(char *)a1 = 0; return 0;
}
typedef uint32_t (*rendermodels_native_16_fn)(void *, void *, void *, uint32_t, void *);
static WINAPI uint32_t rendermodels_16(guest_object *self, void * a0, void * a1, uint32_t a2, void * a3) { // GetRenderModelOriginalPath
    require(self == &rendermodels_object); rendermodels_note(16); rendermodels_native_16_fn fn = (rendermodels_native_16_fn)native_table(self)[16]; (void)fn;
    if (a3) *(int32_t *)a3 = 200; if (a1 && a2) *(char *)a1 = 0; return 0;
}
typedef void * (*rendermodels_native_17_fn)(void *, int32_t);
static WINAPI void * rendermodels_17(guest_object *self, int32_t a0) { // GetRenderModelErrorNameFromEnum
    require(self == &rendermodels_object); rendermodels_note(17); rendermodels_native_17_fn fn = (rendermodels_native_17_fn)native_table(self)[17]; (void)fn;
    void * r = fn(self->native, a0); rendermodels_result(17, (uint64_t)r); return r;
}
static void rm_fns_free_model(void *unused, void *p) { (void)unused; ((void (*)(void *))native_rendermodels_fns[1])(p); }
static void rm_fns_free_tex(void *unused, void *p) { (void)unused; ((void (*)(void *))native_rendermodels_fns[3])(p); }
static WINAPI int32_t rendermodels_fns_0(void *a0, void *a1) {
    require(native_rendermodels_fns != NULL);
    void *np = NULL; int32_t r = ((int32_t (*)(void *, void *))native_rendermodels_fns[0])(a0, &np);
    if (np) *(void **)a1 = rm_wrap(np, 0);
    return r;
}
static WINAPI void rendermodels_fns_1(void *a0) {
    require(native_rendermodels_fns != NULL);
    rm_free(a0, 0, rm_fns_free_model);
}
static WINAPI int32_t rendermodels_fns_2(int32_t a0, void *a1) {
    require(native_rendermodels_fns != NULL);
    void *np = NULL; int32_t r = ((int32_t (*)(int32_t, void *))native_rendermodels_fns[2])(a0, &np);
    if (np) *(void **)a1 = rm_wrap(np, 1);
    return r;
}
static WINAPI void rendermodels_fns_3(void *a0) {
    require(native_rendermodels_fns != NULL);
    rm_free(a0, 1, rm_fns_free_tex);
}
static WINAPI int32_t rendermodels_fns_4(int32_t a0, void *a1, void *a2) {
    require(native_rendermodels_fns != NULL);
    return ((int32_t (*)(int32_t, void *, void *))native_rendermodels_fns[4])(a0, a1, a2);
}
static WINAPI int32_t rendermodels_fns_5(int32_t a0, void *a1) {
    require(native_rendermodels_fns != NULL);
    return ((int32_t (*)(int32_t, void *))native_rendermodels_fns[5])(a0, a1);
}
static WINAPI void rendermodels_fns_6(void *a0) { (void)a0; require(native_rendermodels_fns != NULL); }
static WINAPI uint32_t rendermodels_fns_7(uint32_t a0, void *a1, uint32_t a2) {
    require(native_rendermodels_fns != NULL);
    return ((uint32_t (*)(uint32_t, void *, uint32_t))native_rendermodels_fns[7])(a0, a1, a2);
}
static WINAPI uint32_t rendermodels_fns_8(void) {
    require(native_rendermodels_fns != NULL);
    return ((uint32_t (*)(void))native_rendermodels_fns[8])();
}
static WINAPI uint32_t rendermodels_fns_9(void *a0) {
    require(native_rendermodels_fns != NULL);
    return ((uint32_t (*)(void *))native_rendermodels_fns[9])(a0);
}
static WINAPI uint32_t rendermodels_fns_10(void *a0, uint32_t a1, void *a2, uint32_t a3) {
    require(native_rendermodels_fns != NULL);
    return ((uint32_t (*)(void *, uint32_t, void *, uint32_t))native_rendermodels_fns[10])(a0, a1, a2, a3);
}
static WINAPI uint64_t rendermodels_fns_11(void *a0, void *a1) {
    require(native_rendermodels_fns != NULL);
    return ((uint64_t (*)(void *, void *))native_rendermodels_fns[11])(a0, a1);
}
static WINAPI uint32_t rendermodels_fns_12(void *a0, void *a1, void *a2, uint32_t a3) {
    require(native_rendermodels_fns != NULL);
    return ((uint32_t (*)(void *, void *, void *, uint32_t))native_rendermodels_fns[12])(a0, a1, a2, a3);
}
static WINAPI uint8_t rendermodels_fns_13(void *a0, void *a1, void *a2, void *a3, void *a4) {
    require(native_rendermodels_fns != NULL);
    native_controller_state ns; if (a2) controller_state_to_native(&ns, (const guest_controller_state *)a2);
    return ((uint8_t (*)(void *, void *, void *, void *, void *))native_rendermodels_fns[13])(a0, a1, a2 ? (void *)&ns : NULL, a3, a4);
}
static WINAPI uint8_t rendermodels_fns_14(void *a0, void *a1) {
    require(native_rendermodels_fns != NULL);
    return ((uint8_t (*)(void *, void *))native_rendermodels_fns[14])(a0, a1);
}
static WINAPI uint32_t rendermodels_fns_15(void *a0, void *a1, uint32_t a2, void *a3) {
    (void)a0; require(native_rendermodels_fns != NULL);
    if (a3) *(int32_t *)a3 = 200;
    if (a1 && a2) *(char *)a1 = 0;
    return 0;
}
static WINAPI uint32_t rendermodels_fns_16(void *a0, void *a1, uint32_t a2, void *a3) {
    (void)a0; require(native_rendermodels_fns != NULL);
    if (a3) *(int32_t *)a3 = 200;
    if (a1 && a2) *(char *)a1 = 0;
    return 0;
}
static WINAPI void *rendermodels_fns_17(int32_t a0) {
    require(native_rendermodels_fns != NULL);
    return ((void *(*)(int32_t))native_rendermodels_fns[17])(a0);
}
static void rendermodels_install(void) {
    rendermodels_table[0] = rendermodels_0;
    rendermodels_table[1] = rendermodels_1;
    rendermodels_table[2] = rendermodels_2;
    rendermodels_table[3] = rendermodels_3;
    rendermodels_table[4] = rendermodels_4;
    rendermodels_table[5] = rendermodels_5;
    rendermodels_table[6] = rendermodels_6;
    rendermodels_table[7] = rendermodels_7;
    rendermodels_table[8] = rendermodels_8;
    rendermodels_table[9] = rendermodels_9;
    rendermodels_table[10] = rendermodels_10;
    rendermodels_table[11] = rendermodels_11;
    rendermodels_table[12] = rendermodels_12;
    rendermodels_table[13] = rendermodels_13;
    rendermodels_table[14] = rendermodels_14;
    rendermodels_table[15] = rendermodels_15;
    rendermodels_table[16] = rendermodels_16;
    rendermodels_table[17] = rendermodels_17;
    rendermodels_fns[0] = rendermodels_fns_0;
    rendermodels_fns[1] = rendermodels_fns_1;
    rendermodels_fns[2] = rendermodels_fns_2;
    rendermodels_fns[3] = rendermodels_fns_3;
    rendermodels_fns[4] = rendermodels_fns_4;
    rendermodels_fns[5] = rendermodels_fns_5;
    rendermodels_fns[6] = rendermodels_fns_6;
    rendermodels_fns[7] = rendermodels_fns_7;
    rendermodels_fns[8] = rendermodels_fns_8;
    rendermodels_fns[9] = rendermodels_fns_9;
    rendermodels_fns[10] = rendermodels_fns_10;
    rendermodels_fns[11] = rendermodels_fns_11;
    rendermodels_fns[12] = rendermodels_fns_12;
    rendermodels_fns[13] = rendermodels_fns_13;
    rendermodels_fns[14] = rendermodels_fns_14;
    rendermodels_fns[15] = rendermodels_fns_15;
    rendermodels_fns[16] = rendermodels_fns_16;
    rendermodels_fns[17] = rendermodels_fns_17;
}
// ---- IVRSettings_002 (openvr 1.0.17 class IVRSettings): xrizer's own interface, one typed forwarder per slot (12 slots) ----
static const char *const settings_names[12] = {"GetSettingsErrorNameFromEnum", "Sync", "SetBool", "SetInt32", "SetFloat", "SetString", "GetBool", "GetInt32", "GetFloat", "GetString", "RemoveSection", "RemoveKeyInSection"};
static uint8_t settings_seen[12];
static void settings_note(unsigned slot) {   // the first call of each method is logged
    if (!settings_seen[slot]) { settings_seen[slot] = 1; vx_log("xrizer_guest_bridge: IVRSettings_002::%s (slot %u) called", settings_names[slot], slot); }
}
static void settings_result(unsigned slot, uint64_t value) {   // what xrizer answered the first time
    static uint8_t shown[12]; if (!shown[slot]) { shown[slot] = 1; vx_log("xrizer_guest_bridge: IVRSettings_002::%s returned %llu (%#llx)", settings_names[slot], (unsigned long long)value, (unsigned long long)value); }
}
typedef void * (*settings_native_0_fn)(void *, int32_t);
static WINAPI void * settings_0(guest_object *self, int32_t a0) { // GetSettingsErrorNameFromEnum
    require(self == &settings_object); settings_note(0); settings_native_0_fn fn = (settings_native_0_fn)native_table(self)[0]; (void)fn;
    void * r = fn(self->native, a0); settings_result(0, (uint64_t)r); return r;
}
typedef uint8_t (*settings_native_1_fn)(void *, uint8_t, void *);
static WINAPI uint8_t settings_1(guest_object *self, uint8_t a0, void * a1) { // Sync
    require(self == &settings_object); settings_note(1); settings_native_1_fn fn = (settings_native_1_fn)native_table(self)[1]; (void)fn;
    uint8_t r = fn(self->native, a0, a1); settings_result(1, (uint64_t)r); return r;
}
typedef void (*settings_native_2_fn)(void *, void *, void *, uint8_t, void *);
static WINAPI void settings_2(guest_object *self, void * a0, void * a1, uint8_t a2, void * a3) { // SetBool
    require(self == &settings_object); settings_note(2); settings_native_2_fn fn = (settings_native_2_fn)native_table(self)[2]; (void)fn;
    fn(self->native, a0, a1, a2, a3);
}
typedef void (*settings_native_3_fn)(void *, void *, void *, int32_t, void *);
static WINAPI void settings_3(guest_object *self, void * a0, void * a1, int32_t a2, void * a3) { // SetInt32
    require(self == &settings_object); settings_note(3); settings_native_3_fn fn = (settings_native_3_fn)native_table(self)[3]; (void)fn;
    fn(self->native, a0, a1, a2, a3);
}
typedef void (*settings_native_4_fn)(void *, void *, void *, float, void *);
static WINAPI void settings_4(guest_object *self, void * a0, void * a1, float a2, void * a3) { // SetFloat
    require(self == &settings_object); settings_note(4); settings_native_4_fn fn = (settings_native_4_fn)native_table(self)[4]; (void)fn;
    fn(self->native, a0, a1, a2, a3);
}
typedef void (*settings_native_5_fn)(void *, void *, void *, void *, void *);
static WINAPI void settings_5(guest_object *self, void * a0, void * a1, void * a2, void * a3) { // SetString
    require(self == &settings_object); settings_note(5); settings_native_5_fn fn = (settings_native_5_fn)native_table(self)[5]; (void)fn;
    fn(self->native, a0, a1, a2, a3);
}
typedef uint8_t (*settings_native_6_fn)(void *, void *, void *, void *);
static WINAPI uint8_t settings_6(guest_object *self, void * a0, void * a1, void * a2) { // GetBool
    require(self == &settings_object); settings_note(6); settings_native_6_fn fn = (settings_native_6_fn)native_table(self)[6]; (void)fn;
    uint8_t r = fn(self->native, a0, a1, a2); settings_result(6, (uint64_t)r); return r;
}
typedef int32_t (*settings_native_7_fn)(void *, void *, void *, void *);
static WINAPI int32_t settings_7(guest_object *self, void * a0, void * a1, void * a2) { // GetInt32
    require(self == &settings_object); settings_note(7); settings_native_7_fn fn = (settings_native_7_fn)native_table(self)[7]; (void)fn;
    int32_t r = fn(self->native, a0, a1, a2); settings_result(7, (uint64_t)r); return r;
}
typedef float (*settings_native_8_fn)(void *, void *, void *, void *);
static WINAPI float settings_8(guest_object *self, void * a0, void * a1, void * a2) { // GetFloat
    require(self == &settings_object); settings_note(8); settings_native_8_fn fn = (settings_native_8_fn)native_table(self)[8]; (void)fn;
    float r = fn(self->native, a0, a1, a2); settings_result(8, (uint64_t)(int64_t)(r * 1000.0f)); return r;   /* (logged as milli-units) */
}
typedef void (*settings_native_9_fn)(void *, void *, void *, void *, uint32_t, void *);
static WINAPI void settings_9(guest_object *self, void * a0, void * a1, void * a2, uint32_t a3, void * a4) { // GetString
    require(self == &settings_object); settings_note(9); settings_native_9_fn fn = (settings_native_9_fn)native_table(self)[9]; (void)fn;
    fn(self->native, a0, a1, a2, a3, a4);
}
typedef void (*settings_native_10_fn)(void *, void *, void *);
static WINAPI void settings_10(guest_object *self, void * a0, void * a1) { // RemoveSection
    require(self == &settings_object); settings_note(10); settings_native_10_fn fn = (settings_native_10_fn)native_table(self)[10]; (void)fn;
    fn(self->native, a0, a1);
}
typedef void (*settings_native_11_fn)(void *, void *, void *, void *);
static WINAPI void settings_11(guest_object *self, void * a0, void * a1, void * a2) { // RemoveKeyInSection
    require(self == &settings_object); settings_note(11); settings_native_11_fn fn = (settings_native_11_fn)native_table(self)[11]; (void)fn;
    fn(self->native, a0, a1, a2);
}
static void settings_install(void) {
    settings_table[0] = settings_0;
    settings_table[1] = settings_1;
    settings_table[2] = settings_2;
    settings_table[3] = settings_3;
    settings_table[4] = settings_4;
    settings_table[5] = settings_5;
    settings_table[6] = settings_6;
    settings_table[7] = settings_7;
    settings_table[8] = settings_8;
    settings_table[9] = settings_9;
    settings_table[10] = settings_10;
    settings_table[11] = settings_11;
}
// IVRSystem_020 (OpenVR 1.7.15) is IVRSystem_019 with DriverDebugRequest (slot 43) taken out and two methods added at the end: slots
// 0 to 42 are the same methods with the same arguments, and every slot from 43 on is unsupported here in both layouts. So a caller that
// asks for IVRSystem_020 gets the IVRSystem_019 object, and the native side is always asked for IVRSystem_019. SKSE VR needs this: its
// VR_GetGenericInterface hook answers the game's IVRSystem_019 with its own object on top of IVRSystem_020 (Hooks_VR.cpp), and only that
// object passes controller states on to the plugins registered with SKSE (HIGGS, PLANCK). When IVRSystem_020 is refused, SKSE falls back
// to the plain interface without a word and those plugins never see a button.
static const char *native_name(const char *name) {
    if (!strcmp(name, "IVRSystem_020") || !strcmp(name, "IVRSystem_021")) return "IVRSystem_019";
    if (!strcmp(name, "FnTable:IVRSystem_022") || !strcmp(name, "IVRSystem_026") || !strcmp(name, "FnTable:IVRSystem_026")) return "IVRSystem_022";
    if (!strcmp(name, "IVRCompositor_026")) return "IVRCompositor_022";
    if (!strcmp(name, "FnTable:IVRCompositor_026")) return "FnTable:IVRCompositor_022";
    if (!strcmp(name, "FnTable:IVRCompositor_028") || !strcmp(name, "FnTable:IVRCompositor_027") ||
        !strcmp(name, "IVRCompositor_029") || !strcmp(name, "FnTable:IVRCompositor_029")) return "IVRCompositor_028";
    if (!strcmp(name, "IVRCompositor_027")) return "IVRCompositor_028";
    if (!strcmp(name, "FnTable:IVRRenderModels_006")) return "IVRRenderModels_006";
    if (!strcmp(name, "FnTable:IVRChaperone_004") || !strcmp(name, "IVRChaperone_003") || !strcmp(name, "FnTable:IVRChaperone_003")) return "IVRChaperone_004";
    if (!strcmp(name, "FnTable:IVROverlayView_003")) return "IVROverlayView_003";
    if (!strcmp(name, "FnTable:IVROverlay_027") || !strcmp(name, "IVROverlay_026") || !strcmp(name, "FnTable:IVROverlay_026") ||
        !strcmp(name, "IVROverlay_025") || !strcmp(name, "FnTable:IVROverlay_025") || !strcmp(name, "IVROverlay_024") || !strcmp(name, "FnTable:IVROverlay_024") ||
        !strcmp(name, "IVROverlay_028") || !strcmp(name, "FnTable:IVROverlay_028")) return "IVROverlay_027";
    if (!strcmp(name, "FnTable:IVRInput_010")) return "IVRInput_010";
    if (!strcmp(name, "FnTable:IVRSettings_003")) return "IVRSettings_003";
    if (!strcmp(name, "FnTable:IVRApplications_007") || !strcmp(name, "IVRApplications_006") || !strcmp(name, "FnTable:IVRApplications_006")) return "IVRApplications_007";
    if (!strcmp(name, "FnTable:IVRScreenshots_001")) return "IVRScreenshots_001";
    return name;
}
static int supported(const char *name) {
    return name && (!strcmp(name, "IVRSystem_019") || !strcmp(name, "IVRSystem_020") || !strcmp(name, "IVRSystem_021") || !strcmp(name, "IVRSystem_022") || !strcmp(name, "IVRSystem_026") ||
                    !strcmp(name, "IVRCompositor_022") || !strcmp(name, "IVRCompositor_026") || !strcmp(name, "IVRCompositor_027") || !strcmp(name, "IVRCompositor_028") || !strcmp(name, "IVRCompositor_029") ||
                    !strcmp(name, "IVROverlay_018") || !strcmp(name, "IVROverlay_024") || !strcmp(name, "IVROverlay_025") || !strcmp(name, "IVROverlay_026") || !strcmp(name, "IVROverlay_027") || !strcmp(name, "IVROverlay_028") ||
                    !strcmp(name, "IVROverlayView_003") || !strcmp(name, "IVRChaperone_003") || !strcmp(name, "IVRChaperone_004") ||
                    !strcmp(name, "IVRInput_010") || !strcmp(name, "IVRRenderModels_005") || !strcmp(name, "IVRRenderModels_006") ||
                    !strcmp(name, "IVRSettings_002") || !strcmp(name, "IVRSettings_003") || !strcmp(name, "IVRApplications_006") || !strcmp(name, "IVRApplications_007") ||
                    !strcmp(name, "IVRScreenshots_001") || !strcmp(name, "FnTable:IVRScreenshots_001") ||
                    !strcmp(name, "FnTable:IVRSystem_019") || !strcmp(name, "FnTable:IVRSystem_021") || !strcmp(name, "FnTable:IVRSystem_022") || !strcmp(name, "FnTable:IVRSystem_026") ||
                    !strcmp(name, "FnTable:IVRCompositor_022") || !strcmp(name, "FnTable:IVRCompositor_026") || !strcmp(name, "FnTable:IVRCompositor_027") || !strcmp(name, "FnTable:IVRCompositor_028") || !strcmp(name, "FnTable:IVRCompositor_029") ||
                    !strcmp(name, "FnTable:IVROverlay_024") || !strcmp(name, "FnTable:IVROverlay_025") || !strcmp(name, "FnTable:IVROverlay_026") || !strcmp(name, "FnTable:IVROverlay_027") || !strcmp(name, "FnTable:IVROverlay_028") ||
                    !strcmp(name, "FnTable:IVROverlayView_003") || !strcmp(name, "FnTable:IVRChaperone_003") || !strcmp(name, "FnTable:IVRChaperone_004") ||
                    !strcmp(name, "FnTable:IVRInput_010") || !strcmp(name, "FnTable:IVRRenderModels_005") || !strcmp(name, "FnTable:IVRRenderModels_006") ||
                    !strcmp(name, "FnTable:IVRSettings_003") || !strcmp(name, "FnTable:IVRApplications_006") || !strcmp(name, "FnTable:IVRApplications_007"));
}
static WINAPI int core_version(guest_object *self, const char *name) {
    require(self == &core && name); if (!supported(name)) return 106;
    if (!strcmp(native_name(name), "IVRSettings_003") || !strcmp(native_name(name), "IVRSettings_002") || !strcmp(native_name(name), "IVRScreenshots_001")) return 0;
    native_version_fn fn = (native_version_fn)native_table(self)[2]; return fn(self->native, native_name(name));
}
static WINAPI uint8_t core_present(guest_object *self) {
    require(self == &core); native_present_fn fn = (native_present_fn)native_table(self)[4]; return fn(self->native);
}
static WINAPI void *core_interface(guest_object *self, const char *name, int *error) {
    require(self == &core && initialized && name);
    if (!supported(name)) { vx_log("xrizer_guest_bridge: unsupported interface %s", name); if (error) *error = 106; return NULL; }
    int want_fntable = !strncmp(name, "FnTable:", 8);
    const char *nname = native_name(name);
    if (!strcmp(nname, "IVRScreenshots_001")) { if (error) *error = 0; return want_fntable ? (void *)ss1_fns : (void *)&ss1_object; }
    native_interface_fn fn = (native_interface_fn)native_table(self)[3];
    if (strcmp(name, nname)) vx_log("xrizer_guest_bridge: %s is answered with the %s object", name, nname);
    void *p = fn(self->native, nname, error);
    vx_log("xrizer_guest_bridge: actual native interface %s pointer %p error %d", nname, p, error ? *error : -1);
    if (!p) return NULL;
    if (!strcmp(nname, "IVRSystem_019")) { system_object.native = p; return &system_object; }
    if (!strcmp(nname, "IVRSystem_022")) {
        system22_object.native = p;
        if (!strcmp(name, "IVRSystem_026") || !strcmp(name, "FnTable:IVRSystem_026")) {
            system26_object.native = p;
            return want_fntable ? (void *)system26_fns : (void *)&system26_object;
        }
        return want_fntable ? (void *)system22_fns : (void *)&system22_object;
    }
    if (!strcmp(nname, "IVRCompositor_022")) { compositor.native = p; return &compositor; }
    if (!strcmp(nname, "IVRCompositor_028")) {
        comp28_object.native = p;
        if (!strcmp(name, "IVRCompositor_029") || !strcmp(name, "FnTable:IVRCompositor_029")) {
            comp29_object.native = p;
            return want_fntable ? (void *)comp29_fns : (void *)&comp29_object;
        }
        return want_fntable ? (void *)comp28_fns : (void *)&comp28_object;
    }
    if (!strcmp(nname, "IVROverlay_018")) { overlay.native = p; return &overlay; }
    if (!strcmp(nname, "IVROverlay_027")) {
        ov27_object.native = p;
        if (!strcmp(name, "IVROverlay_028") || !strcmp(name, "FnTable:IVROverlay_028")) {
            ov28_object.native = p;
            return want_fntable ? (void *)ov28_fns : (void *)&ov28_object;
        }
        return want_fntable ? (void *)ov27_fns : (void *)&ov27_object;
    }
    if (!strcmp(nname, "IVROverlayView_003")) { ovview_object.native = p; return want_fntable ? (void *)ovview_fns : (void *)&ovview_object; }
    if (!strcmp(nname, "IVRChaperone_004")) { chap_object.native = p; return want_fntable ? (void *)chap_fns : (void *)&chap_object; }
    if (!strcmp(nname, "IVRInput_010")) { input10_object.native = p; return want_fntable ? (void *)input10_fns : (void *)&input10_object; }
    if (!strcmp(nname, "IVRRenderModels_005")) { rendermodels_object.native = p; return &rendermodels_object; }
    if (!strcmp(nname, "IVRRenderModels_006")) { rm6_object.native = p; return want_fntable ? (void *)rm6_fns : (void *)&rm6_object; }
    if (!strcmp(nname, "IVRSettings_002")) { settings_object.native = p; return &settings_object; }
    if (!strcmp(nname, "IVRSettings_003")) { settings3_object.native = p; return want_fntable ? (void *)settings3_fns : (void *)&settings3_object; }
    if (!strcmp(nname, "IVRApplications_007")) { apps7_object.native = p; return want_fntable ? (void *)apps7_fns : (void *)&apps7_object; }
    if (!strcmp(nname, "FnTable:IVRSystem_019") || !strcmp(nname, "FnTable:IVRSystem_021")) { native_system_fns = p; return system_fns; }
    if (!strcmp(nname, "FnTable:IVRCompositor_022")) { native_compositor_fns = p; return compositor_fns; }
    if (!strcmp(nname, "FnTable:IVRRenderModels_005")) { native_rendermodels_fns = p; return rendermodels_fns; }
    if (error) *error = 106; return NULL;
}
static WINAPI void render_size(guest_object *self, uint32_t *width, uint32_t *height) {
    require(self == &system_object); native_size_fn fn = (native_size_fn)native_table(self)[0]; fn(self->native, width, height);
}
static WINAPI matrix44 *member_projection(guest_object *self, matrix44 *out, int eye, float near_z, float far_z) {
    require(self == &system_object && out); native_projection_fn fn = (native_projection_fn)native_table(self)[1];
    *out = fn(self->native, eye, near_z, far_z); return out;
}
// OpenVR slot 2. The native method writes the four tangents; top and bottom stay in its order.
static WINAPI void projection_raw(guest_object *self, int eye, float *left, float *right, float *top, float *bottom) {
    require(self == &system_object);
    native_raw_fn fn = (native_raw_fn)native_table(self)[2];
    fn(self->native, eye, left, right, top, bottom);
}
static WINAPI matrix34 *member_transform(guest_object *self, matrix34 *out, int eye) {
    require(self == &system_object && out); native_transform_fn fn = (native_transform_fn)native_table(self)[4];
    *out = fn(self->native, eye); return out;
}
static WINAPI matrix44 *fntable_projection(matrix44 *out, int eye, float near_z, float far_z) {
    require(native_system_fns && out); native_projection_c_fn fn = (native_projection_c_fn)native_system_fns[1];
    *out = fn(eye, near_z, far_z); return out;
}
static WINAPI void fntable_raw(int eye, float *left, float *right, float *top, float *bottom) {
    require(native_system_fns != NULL);
    void (*fn)(int, float *, float *, float *, float *) = (void (*)(int, float *, float *, float *, float *))native_system_fns[2];
    fn(eye, left, right, top, bottom);
}
static WINAPI matrix34 *fntable_transform(matrix34 *out, int eye) {
    require(native_system_fns && out); native_transform_c_fn fn = (native_transform_c_fn)native_system_fns[4];
    *out = fn(eye); return out;
}
static WINAPI void fntable_render_size(uint32_t *width, uint32_t *height) {
    require(native_system_fns != NULL);
    ((void (*)(uint32_t *, uint32_t *))native_system_fns[0])(width, height);
}
static WINAPI void fntable_dxgi_output(int32_t *adapter) {
    require(native_system_fns != NULL);
    ((void (*)(int32_t *))native_system_fns[7])(adapter);
}
static WINAPI uint32_t fntable_controller_index(int role) {
    require(native_system_fns != NULL);
    return ((uint32_t (*)(int))native_system_fns[18])(role);
}
static WINAPI int fntable_controller_role(uint32_t index) {
    require(native_system_fns != NULL);
    return ((int (*)(uint32_t))native_system_fns[19])(index);
}
static WINAPI int fntable_device_class(uint32_t device) {
    require(native_system_fns != NULL);
    return ((int (*)(uint32_t))native_system_fns[20])(device);
}
static WINAPI uint8_t fntable_device_connected(uint32_t device) {
    require(native_system_fns != NULL);
    return ((uint8_t (*)(uint32_t))native_system_fns[21])(device);
}
static WINAPI uint8_t fntable_bool_property(uint32_t device, int property, int *error) {
    require(native_system_fns != NULL);
    return ((uint8_t (*)(uint32_t, int, int *))native_system_fns[22])(device, property, error);
}
static WINAPI float fntable_float_property(uint32_t device, int property, int *error) {
    require(native_system_fns != NULL);
    return ((float (*)(uint32_t, int, int *))native_system_fns[23])(device, property, error);
}
static WINAPI int32_t fntable_int32_property(uint32_t device, int property, int *error) {
    require(native_system_fns != NULL);
    return ((int32_t (*)(uint32_t, int, int *))native_system_fns[24])(device, property, error);
}
static WINAPI uint64_t fntable_uint64_property(uint32_t device, int property, int *error) {
    require(native_system_fns != NULL);
    return ((uint64_t (*)(uint32_t, int, int *))native_system_fns[25])(device, property, error);
}
static WINAPI uint32_t fntable_string_property(uint32_t device, int property, char *value, uint32_t capacity, int *error) {
    require(native_system_fns != NULL);
    return ((uint32_t (*)(uint32_t, int, char *, uint32_t, int *))native_system_fns[28])(device, property, value, capacity, error);
}
static WINAPI uint8_t fntable_poll_event(void *event, uint32_t size) {
    require(native_system_fns != NULL);
    _Alignas(8) unsigned char native_event[60] = {0};
    uint8_t result = ((uint8_t (*)(void *, uint32_t))native_system_fns[30])(event ? native_event : NULL, size >= 20 ? sizeof native_event : 0);
    if (result) {
        if (!event || size < 20) unsupported_slot("FnTable:IVRSystem_019 invalid native event", 30);
        memcpy(event, native_event, 12);
        memcpy((unsigned char *)event + 16, native_event + 12, 4);
    }
    return result;
}
static WINAPI hidden_mesh *fntable_hidden_area_mesh(hidden_mesh *out, int eye, int kind) {
    require(native_system_fns && out);
    hidden_mesh result = ((hidden_mesh (*)(int, int))native_system_fns[33])(eye, kind);
    if (!result.triangles) { out->vertices = NULL; out->triangles = 0; return out; }
    if (!result.vertices || result.triangles > 4096 || eye < 0 || eye > 1 || kind < 0 || kind > 2)
        unsupported_slot("FnTable:IVRSystem_019 invalid hidden mesh", 33);
    static float *mesh_copy[2][3];
    size_t bytes = (size_t)result.triangles * 3 * 2 * sizeof(float);
    float *copy = malloc(bytes);
    if (!copy) unsupported_slot("FnTable:IVRSystem_019 hidden mesh out of memory", 33);
    memcpy(copy, result.vertices, bytes);
    mesh_copy[eye][kind] = copy;
    out->vertices = copy; out->triangles = result.triangles; return out;
}
static WINAPI uint8_t fntable_input_available(void) {
    require(native_system_fns != NULL);
    return ((uint8_t (*)(void))native_system_fns[39])();
}
static int guest_tracking_space = 1;
static int seated_zero_valid = 0;
static int seated_reset_pending = 1;
static float seated_p0[3] = { 0, 0, 0 };
static float seated_cos = 1.0f, seated_sin = 0.0f;

static void apply_seated_poses(int origin, void *render, uint32_t render_count, void *game, uint32_t game_count) {
    if (origin != 0) return;
    if (seated_reset_pending || !seated_zero_valid) {
        const uint8_t *src = render && render_count ? (const uint8_t *)VX_LOW(render) : (game && game_count ? (const uint8_t *)VX_LOW(game) : NULL);
        if (src && src[76]) {
            float m[12]; memcpy(m, src, sizeof m);
            seated_p0[0] = m[3]; seated_p0[1] = m[7]; seated_p0[2] = m[11];
            float bx = m[2], bz = m[10], len = sqrtf(bx * bx + bz * bz);
            if (len > 1e-4f) { seated_cos = bz / len; seated_sin = bx / len; }
            else { seated_cos = 1.0f; seated_sin = 0.0f; }
            seated_zero_valid = 1;
            seated_reset_pending = 0;
            vx_log("xrizer_guest_bridge: seated zero captured at (%.3f, %.3f, %.3f) yaw_cs=(%.3f, %.3f)",
                   seated_p0[0], seated_p0[1], seated_p0[2], seated_cos, seated_sin);
        }
    }
    if (!seated_zero_valid) return;
    void *arrays[2] = { render, game };
    uint32_t counts[2] = { render_count, game_count };
    for (int a = 0; a < 2; a++) {
        uint8_t *base = arrays[a] ? (uint8_t *)VX_LOW(arrays[a]) : NULL;
        for (uint32_t i = 0; base && i < counts[a]; i++) {
            uint8_t *d = base + 80 * (size_t)i;
            if (!d[76]) continue;
            float p[18]; memcpy(p, d, sizeof p);
            for (int col = 0; col < 3; col++) {
                float x = p[col], z = p[8 + col];
                p[col] = seated_cos * x - seated_sin * z;
                p[8 + col] = seated_sin * x + seated_cos * z;
            }
            float dx = p[3] - seated_p0[0], dy = p[7] - seated_p0[1], dz = p[11] - seated_p0[2];
            p[3] = seated_cos * dx - seated_sin * dz;
            p[7] = dy;
            p[11] = seated_sin * dx + seated_cos * dz;
            for (int v = 12; v <= 15; v += 3) {
                float vx = p[v], vz = p[v + 2];
                p[v] = seated_cos * vx - seated_sin * vz;
                p[v + 2] = seated_sin * vx + seated_cos * vz;
            }
            memcpy(d, p, sizeof p);
        }
    }
}

static WINAPI void fntable_get_device_to_absolute_tracking_pose(int origin, float predicted_seconds, void *poses, uint32_t count) {
    require(native_system_fns != NULL);
    ((void (*)(int, float, void *, uint32_t))native_system_fns[11])(origin, predicted_seconds, poses, count);
    apply_seated_poses(origin, poses, count, NULL, 0);
}
static WINAPI void fntable_reset_seated_zero_pose(void) {
    require(native_system_fns != NULL);
    /* xrizer::openxr_data::reset_tracking_space panics on visionOS; handle seated origin locally. */
    seated_reset_pending = 1;
    vx_log("xrizer_guest_bridge: ResetSeatedZeroPose requested");
}
static void copy_controller_state(void *guest, const native_controller_state *n);
static WINAPI uint8_t fntable_controller_state(uint32_t device, void *state, uint32_t size) {
    require(native_system_fns != NULL);
    if (!state || size != sizeof(guest_controller_state)) return 0;
    native_controller_state ns; memset(&ns, 0, sizeof ns);
    uint8_t r = ((uint8_t (*)(uint32_t, void *, uint32_t))native_system_fns[34])(device, &ns, sizeof ns);
    copy_controller_state(state, &ns);
    return r;
}
static WINAPI uint8_t fntable_controller_state_pose(int origin, uint32_t device, void *state, uint32_t size, void *pose) {
    require(native_system_fns != NULL);
    if (!state || size != sizeof(guest_controller_state)) return 0;
    native_controller_state ns; memset(&ns, 0, sizeof ns);
    uint8_t r = ((uint8_t (*)(int, uint32_t, void *, uint32_t, void *))native_system_fns[35])(origin, device, &ns, sizeof ns, pose);
    copy_controller_state(state, &ns);
    return r;
}
static WINAPI void fntable_haptic_pulse(uint32_t device, uint32_t axis, uint16_t duration_us) {
    require(native_system_fns != NULL);
    ((void (*)(uint32_t, uint32_t, uint16_t))native_system_fns[36])(device, axis, duration_us);
}
static WINAPI void fntable_acknowledge_quit_exiting(void) {
    require(native_system_fns != NULL);
    ((void (*)(void))native_system_fns[44])();
}
static WINAPI const char *fntable_get_runtime_version(void) {
    require(native_system_fns != NULL);
    return ((const char *(*)(void))native_system_fns[46])();
}
static WINAPI void fntable_tracking_space(int origin) {
    require(native_compositor_fns != NULL);
    guest_tracking_space = origin;
    vx_log("xrizer_guest_bridge: FnTable SetTrackingSpace(%d)", origin);
    ((void (*)(int))native_compositor_fns[0])(origin);
}
static void note_poses(const char *what, int result, const void *render, uint32_t count);
static WINAPI int fntable_wait_poses(void *render, uint32_t render_count, void *game, uint32_t game_count) {
    require(native_compositor_fns != NULL);
    static uint64_t last_exit_ns;
    uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (last_exit_ns && t0 - last_exit_ns > 200000000ULL)
        vx_log("xrizer_guest_bridge: gap outside WaitGetPoses %.1f ms", (double)(t0 - last_exit_ns) / 1e6);
    vx_in_wait++;
    int r = ((int (*)(void *, uint32_t, void *, uint32_t))native_compositor_fns[2])(render, render_count, game, game_count);
    vx_in_wait--;
    uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (t1 - t0 > 200000000ULL)
        vx_log("xrizer_guest_bridge: stall inside WaitGetPoses %.1f ms (r=%d)", (double)(t1 - t0) / 1e6, r);
    last_exit_ns = t1;
    apply_seated_poses(guest_tracking_space, render, render_count, game, game_count);
    note_poses("FnTable WaitGetPoses", r, render, render_count);
    vx_diag_rtti_array_tick();
    return r;
}
static WINAPI int fntable_last_poses(void *render, uint32_t render_count, void *game, uint32_t game_count) {
    require(native_compositor_fns != NULL);
    int r = ((int (*)(void *, uint32_t, void *, uint32_t))native_compositor_fns[3])(render, render_count, game, game_count);
    apply_seated_poses(guest_tracking_space, render, render_count, game, game_count);
    note_poses("FnTable GetLastPoses", r, render, render_count);
    return r;
}
static WINAPI int fntable_one_pose(uint32_t index, void *render, void *game) {
    require(native_compositor_fns != NULL);
    int r = ((int (*)(uint32_t, void *, void *))native_compositor_fns[4])(index, render, game);
    if (index == 0) apply_seated_poses(guest_tracking_space, render, render ? 1 : 0, game, game ? 1 : 0);
    return r;
}
static WINAPI int fntable_submit(int eye, const void *texture, const void *bounds, int flags) {
    require(native_compositor_fns != NULL);
    static unsigned noted;
    int note = noted < 4;
    if (note) {
        vx_log("xrizer_guest_bridge: FnTable Submit eye %d flags %#x", eye, flags);
        noted++;
    }
    int pass_flags = (flags & ~0x38); /* strip TextureWithPose(0x08), TextureWithDepth(0x10), FrameDiscontinuities(0x20) */
    int r = ((int (*)(int, const void *, const void *, int))native_compositor_fns[5])(eye, texture, bounds, pass_flags);
    if (note) vx_log("xrizer_guest_bridge: FnTable Submit result %d", r);
    return r;
}
static WINAPI void fntable_handoff(void) {
    require(native_compositor_fns != NULL);
    ((void (*)(void))native_compositor_fns[7])();
}
static WINAPI uint8_t fntable_frame_timing(void *timing, uint32_t frames_ago) {
    require(native_compositor_fns != NULL);
    return ((uint8_t (*)(void *, uint32_t))native_compositor_fns[8])(timing, frames_ago);
}
static WINAPI uint8_t fntable_can_render_scene(void) {
    require(native_compositor_fns != NULL);
    return ((uint8_t (*)(void))native_compositor_fns[24])();
}
static WINAPI int fntable_get_tracking_space(void) {
    require(native_compositor_fns != NULL);
    return ((int (*)(void))native_compositor_fns[1])();
}
static WINAPI void fntable_clear_last_submitted_frame(void) {
    require(native_compositor_fns != NULL);
    ((void (*)(void))native_compositor_fns[6])();
}
static WINAPI void fntable_fade_to_color(float seconds, float r, float g, float b, float a, uint8_t background) {
    require(native_compositor_fns != NULL);
    ((void (*)(float, float, float, float, float, uint8_t))native_compositor_fns[12])(seconds, r, g, b, a, background);
}
static WINAPI void fntable_fade_grid(float seconds, uint8_t fade_in) {
    require(native_compositor_fns != NULL);
    ((void (*)(float, uint8_t))native_compositor_fns[14])(seconds, fade_in);
}
static WINAPI void fntable_force_interleaved_reprojection(uint8_t override) {
    require(native_compositor_fns != NULL);
    ((void (*)(uint8_t))native_compositor_fns[30])(override);
}
static WINAPI void fntable_suspend_rendering(uint8_t suspend) {
    require(native_compositor_fns != NULL);
    ((void (*)(uint8_t))native_compositor_fns[32])(suspend);
}
static WINAPI void fntable_set_explicit_timing_mode(int mode) {
    require(native_compositor_fns != NULL);
    ((void (*)(int))native_compositor_fns[41])(mode);
}
static WINAPI int fntable_submit_explicit_timing_data(void) {
    require(native_compositor_fns != NULL);
    return ((int (*)(void))native_compositor_fns[42])();
}
// (TrackedDevicePose_t, 80 bytes on both sides: a 3x4 matrix, two vectors, eTrackingResult, bPoseIsValid, bDeviceIsConnected)
static void note_poses(const char *what, int result, const void *render, uint32_t count) {
    static unsigned calls; calls++;
    if (calls > 30 && calls % 120) return;
    const uint8_t *p = render ? VX_LOW(render) : NULL;
    int32_t tracking = 0; float m[12] = { 0 };
    if (p && count) { memcpy(m, p, sizeof m); memcpy(&tracking, p + 72, 4); }
    vx_log("xrizer_guest_bridge: %s call %u result %d, %u render poses; HMD tracking %d valid %u connected %u position %.3f %.3f %.3f", what, calls, result,
           count, tracking, p && count ? p[76] : 0, p && count ? p[77] : 0, m[3], m[7], m[11]);
    // Read-only: every other device the array reports connected (index, tracking result, valid, position).
    for (uint32_t i = 1; p && i < count && i < 64; i++) {
        const uint8_t *d = p + 80 * (size_t)i;
        if (!d[77]) continue;
        float n[12]; int32_t t; memcpy(n, d, sizeof n); memcpy(&t, d + 72, 4);
        vx_log("xrizer_guest_bridge: %s call %u device %u tracking %d valid %u connected 1 position %.3f %.3f %.3f", what, calls, i, t, d[76], n[3], n[7], n[11]);
    }
}
static WINAPI int wait_poses(guest_object *self, void *render, uint32_t render_count, void *game, uint32_t game_count) {
    require(self == &compositor); native_wait_fn fn = (native_wait_fn)native_table(self)[2];
    vx_in_wait++;
    int r = fn(self->native, render, render_count, game, game_count);
    vx_in_wait--;
    note_poses("WaitGetPoses", r, render, render_count);
    vx_diag_rtti_array_tick();
    return r;
}
static WINAPI int last_poses(guest_object *self, void *render, uint32_t render_count, void *game, uint32_t game_count) {
    require(self == &compositor); native_wait_fn fn = (native_wait_fn)native_table(self)[3];
    int r = fn(self->native, render, render_count, game, game_count);
    note_poses("GetLastPoses", r, render, render_count);
    return r;
}
static WINAPI int one_pose(guest_object *self, uint32_t index, void *render, void *game) {
    require(self == &compositor); native_one_pose_fn fn = (native_one_pose_fn)native_table(self)[4];
    return fn(self->native, index, render, game);
}
// Who asks: the images on the program's stack above a call into this bridge, nearest first, each once in a row
// ("skyrimvrtools.dll < higgs_vr.dll < skyrimvrtools.dll < VRIK.dll < SkyrimVR.exe"), counted per distinct chain and logged now
// and then. With script-extender plugins the game's OpenVR calls pass through their wrappers and hooks; this shows whether a
// plugin's callback is in the chain at all (2026-11-14: HIGGS never saw a button the bridge had returned).
#if defined(__aarch64__)
#include "arm64.h"
static void note_callers(int which, const char *what) {
    enum { CHAINS = 12 };
    static struct { char chain[192]; unsigned n; } tab[2][CHAINS];
    static unsigned total[2];
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    uint8_t *teb = vx_teb(); x86_ctx *c = vx_x86_ctx();
    if (!teb || !c) return;
    const uint64_t *sp = (const uint64_t *)(uintptr_t)c->gpr[4];
    uint64_t top = *(uint64_t *)(teb + TEB_STACK_BASE);
    if (!sp || (uint64_t)(uintptr_t)sp >= top || top - (uint64_t)(uintptr_t)sp > (256ull << 20)) return;
    char chain[192] = ""; size_t used = 0; int shown = 0; const vx_image *prev = NULL;
    for (int i = 0; i < 2048 && shown < 7 && (uint64_t)(uintptr_t)(sp + i) < top; i++) {
        const vx_image *f = vx_image_at(sp[i]);
        if (!f || sp[i] - 6 <= (uint64_t)(uintptr_t)f->base) continue;
        const uint8_t *r = (const uint8_t *)(uintptr_t)sp[i];          // (a return address: just after a call instruction)
        if (!(r[-5] == 0xe8 || (r[-6] == 0xff && (r[-5] & 0x38) == 0x10) || (r[-2] == 0xff && (r[-1] & 0x38) == 0x10) || (r[-3] == 0xff && (r[-2] & 0x38) == 0x10))) continue;
        if (f == prev) continue;
        prev = f;
        int w = snprintf(chain + used, sizeof chain - used, "%s%s", shown ? " < " : "", f->name);
        if (w < 0 || (size_t)w >= sizeof chain - used) break;
        used += (size_t)w; shown++;
    }
    pthread_mutex_lock(&lock);
    int at = -1;
    for (int i = 0; i < CHAINS; i++) {
        if (tab[which][i].n && !strcmp(tab[which][i].chain, chain)) { at = i; break; }
        if (!tab[which][i].n && at < 0) at = i;
    }
    if (at >= 0) { if (!tab[which][at].n) snprintf(tab[which][at].chain, sizeof tab[which][at].chain, "%s", chain); tab[which][at].n++; }
    unsigned t = ++total[which];
    if (t == 200 || t == 2000 || !(t % 20000))
        for (int i = 0; i < CHAINS; i++)
            if (tab[which][i].n) vx_log("xrizer_guest_bridge: callers of %s after %u calls: %u from %s", what, t, tab[which][i].n, tab[which][i].chain[0] ? tab[which][i].chain : "(none found)");
    pthread_mutex_unlock(&lock);
}
#else
static void note_callers(int which, const char *what) { (void)which; (void)what; }
#endif
static WINAPI uint32_t controller_index(guest_object *self, int role) {
    require(self == &system_object); native_role_fn fn = (native_role_fn)native_table(self)[18];
    uint32_t r = fn(self->native, role);
    note_callers(0, "slot18 (controller index for a role)");
    static unsigned calls; calls++;
    if (calls <= 8 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot18 role %d -> device %u (call %u)", role, r, calls);
    return r;
}
// IVRSystem slot 19, GetControllerRoleForTrackedDeviceIndex(uint32_t index) -> ETrackedControllerRole (a 32-bit enum); scalars only.
typedef int (*native_index_role_fn)(void *, uint32_t);
static WINAPI int controller_role(guest_object *self, uint32_t index) {
    require(self == &system_object); native_index_role_fn fn = (native_index_role_fn)native_table(self)[19];
    int r = fn(self->native, index);
    static unsigned calls; calls++;
    if (calls <= 8 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot19 device %u -> role %d (call %u)", index, r, calls);
    return r;
}
// System019 Windows VREvent_t data is at byte 16; the pinned Apple native
// VREvent_t data is at byte 12. Current xrizer emits controller-sized payloads.
static WINAPI uint8_t poll_event(guest_object *self, void *event, uint32_t size) {
    require(self == &system_object);
    if (overlay_keyboard_event(event,size,1)) return 1;   // ShowKeyboard's events (see the IVROverlay keyboard note)
    native_poll_event_fn fn=(native_poll_event_fn)native_table(self)[30];
    _Alignas(8) unsigned char native_event[60]={0};
    uint8_t result=fn(self->native,event ? native_event : NULL,size >= 20 ? sizeof native_event : 0);
    if (result) {
        if (!event || size < 20) unsupported_slot("IVRSystem_019 invalid native event",30);
        memcpy(event,native_event,12);
        memcpy((unsigned char *)event+16,native_event+12,4);
    }
    if (result) { uint32_t type, device; memcpy(&type, native_event, 4); memcpy(&device, native_event + 4, 4);
        vx_log("xrizer_guest_bridge: System019 slot30 size %u result 1 event type %u device %u",size,type,device); }
    else vx_log("xrizer_guest_bridge: System019 slot30 size %u result 0",size);
    return result;
}
static WINAPI hidden_mesh *hidden_area_mesh(guest_object *self, hidden_mesh *out, int eye, int kind) {
    require(self == &system_object && out);
    native_hidden_mesh_fn fn=(native_hidden_mesh_fn)native_table(self)[33];
    hidden_mesh result=fn(self->native,eye,kind);
    vx_log("xrizer_guest_bridge: System019 slot33 eye %d type %d native vertices %p triangles %u",
           eye,kind,result.vertices,result.triangles);
    // The native pointer is xrizer's leaked Rust allocation: no established guest-addressability or lifetime. Copy the mesh
    // (HmdVector2_t[3 * triangles], two floats a vertex) into a bridge-owned buffer per (eye, kind) that the guest reads as plain
    // memory (the AOT code shares the process address space) and that stays valid until the next call for the same eye and kind;
    // a replaced buffer is leaked, not freed, in case the game still holds the old pointer. A zero mesh is passed on as an empty one.
    if (!result.triangles) { out->vertices=NULL; out->triangles=0; return out; }   // (a leaked empty Vec is a dangling non-null pointer)
    if (!result.vertices || result.triangles > 4096 || eye < 0 || eye > 1 || kind < 0 || kind > 2)
        unsupported_slot("IVRSystem_019 invalid hidden mesh",33);
    static float *mesh_copy[2][3];
    size_t bytes=(size_t)result.triangles*3*2*sizeof(float);
    float *copy=malloc(bytes);
    if (!copy) unsupported_slot("IVRSystem_019 hidden mesh out of memory",33);
    memcpy(copy,result.vertices,bytes);
    mesh_copy[eye][kind]=copy;
    out->vertices=copy; out->triangles=result.triangles; return out;
}
static WINAPI void dxgi_output(guest_object *self, int32_t *adapter) {
    require(self == &system_object);
    native_dxgi_output_fn fn=(native_dxgi_output_fn)native_table(self)[7];
    fn(self->native,adapter);
    vx_log("xrizer_guest_bridge: System019 slot7 output %d",adapter ? *adapter : -1);
}
static WINAPI uint32_t string_property(guest_object *self, uint32_t device, int property, char *value, uint32_t capacity, int *error) {
    require(self == &system_object);
    native_string_property_fn fn = (native_string_property_fn)native_table(self)[28];
    uint32_t result=fn(self->native, device, property, value, capacity, error);
    vx_log("xrizer_guest_bridge: System019 slot28 device %u property %d capacity %u result %u error %d",
           device,property,capacity,result,error ? *error : -1);
    return result;
}
static WINAPI uint8_t input_available(guest_object *self) {
    require(self == &system_object); native_present_fn fn = (native_present_fn)native_table(self)[39];
    uint8_t r = fn(self->native);
    static unsigned calls; calls++;
    if (calls <= 3 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot39 IsInputAvailable %u (call %u)", r, calls);
    return r;
}
// IVRSystem_019 slots 20-25, 34-36: scalars, enums and the caller's error pointer pass through unchanged
// (ETrackedPropertyError and ETrackedDeviceClass are 32-bit enums on both sides; TrackedDevicePose_t is 80 bytes on
// both, see note_poses); only VRControllerState001_t is repacked.
static WINAPI int device_class(guest_object *self, uint32_t device) {
    require(self == &system_object); native_device_class_fn fn = (native_device_class_fn)native_table(self)[20];
    int r = fn(self->native, device);
    static unsigned calls; calls++;
    if (calls <= 8 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot20 device %u class %d (call %u)", device, r, calls);
    return r;
}
static WINAPI uint8_t device_connected(guest_object *self, uint32_t device) {
    require(self == &system_object); native_device_bool_fn fn = (native_device_bool_fn)native_table(self)[21];
    uint8_t r = fn(self->native, device);
    static unsigned calls; calls++;
    if (calls <= 8 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot21 device %u connected %u (call %u)", device, r, calls);
    return r;
}
static void note_property(unsigned slot, uint32_t device, int property, const int *error, double value) {
    static unsigned calls[4]; unsigned n = ++calls[slot - 22];
    if (n <= 16 || !(n % 1000)) vx_log("xrizer_guest_bridge: System019 slot%u device %u property %d value %g error %d (call %u)",
                                     slot, device, property, value, error ? *error : -1, n);
}
static WINAPI uint8_t bool_property(guest_object *self, uint32_t device, int property, int *error) {
    require(self == &system_object); native_bool_property_fn fn = (native_bool_property_fn)native_table(self)[22];
    uint8_t r = fn(self->native, device, property, error); note_property(22, device, property, error, r); return r;
}
static WINAPI float float_property(guest_object *self, uint32_t device, int property, int *error) {
    require(self == &system_object); native_float_property_fn fn = (native_float_property_fn)native_table(self)[23];
    float r = fn(self->native, device, property, error); note_property(23, device, property, error, r); return r;
}
static WINAPI int32_t int32_property(guest_object *self, uint32_t device, int property, int *error) {
    require(self == &system_object); native_int32_property_fn fn = (native_int32_property_fn)native_table(self)[24];
    int32_t r = fn(self->native, device, property, error); note_property(24, device, property, error, r); return r;
}
static WINAPI uint64_t uint64_property(guest_object *self, uint32_t device, int property, int *error) {
    require(self == &system_object); native_uint64_property_fn fn = (native_uint64_property_fn)native_table(self)[25];
    uint64_t r = fn(self->native, device, property, error); note_property(25, device, property, error, (double)r); return r;
}
static void copy_controller_state(void *guest, const native_controller_state *n) {
    guest_controller_state g = { .packet = n->packet, .pressed = n->pressed, .touched = n->touched };
    memcpy(g.axis, n->axis, sizeof g.axis);
    memcpy(guest, &g, sizeof g);
}
static void note_controller_state(unsigned slot, uint32_t device, uint32_t size, uint8_t r, const native_controller_state *n) {
    static unsigned calls[2], changes; unsigned c = ++calls[slot - 34];
    // A state that differs from the one this device last returned is logged too ("changed"), so what the guest read
    // after an input change is on record (bounded).
    static struct { uint64_t pressed, touched; float axis[6]; uint8_t seen; } last[2][16];
    int changed = 0;
    if (r && device < 16) {
        __typeof__(last[0][0]) *l = &last[slot - 34][device];
        changed = l->seen && (l->pressed != n->pressed || l->touched != n->touched || memcmp(l->axis, n->axis, sizeof l->axis));
        l->pressed = n->pressed; l->touched = n->touched; memcpy(l->axis, n->axis, sizeof l->axis); l->seen = 1;
    }
    if (changed && ++changes <= 4000)
        vx_log("xrizer_guest_bridge: System019 slot%u device %u changed: packet %u pressed %#llx touched %#llx axis0 %.3f %.3f "
            "axis1 %.3f axis2 %.3f (call %u, change %u)", slot, device, n->packet, (unsigned long long)n->pressed,
            (unsigned long long)n->touched, n->axis[0], n->axis[1], n->axis[2], n->axis[4], c, changes);
    if (c <= 8 || !(c % 1000)) vx_log("xrizer_guest_bridge: System019 slot%u device %u size %u result %u packet %u pressed %#llx touched %#llx "
        "axis0 %.3f %.3f axis1 %.3f (call %u)", slot, device, size, r, n->packet, (unsigned long long)n->pressed,
        (unsigned long long)n->touched, n->axis[0], n->axis[1], n->axis[2], c);
}
// The guest's size is the Windows struct's (64); xrizer is called with its own (60) and the result is repacked.
// Another size is a struct this bridge does not know: refused, nothing written, as xrizer itself refuses one.
static WINAPI uint8_t controller_state(guest_object *self, uint32_t device, void *state, uint32_t size) {
    require(self == &system_object); native_controller_state_fn fn = (native_controller_state_fn)native_table(self)[34];
    if (!state || size != sizeof(guest_controller_state)) { vx_log("xrizer_guest_bridge: System019 slot34 refused size %u state %p", size, state); return 0; }
    native_controller_state n; memset(&n, 0, sizeof n);
    uint8_t r = fn(self->native, device, &n, sizeof n);
    copy_controller_state(state, &n); note_controller_state(34, device, size, r, &n);
    note_callers(1, "slot34 (controller state)");
    return r;
}
static WINAPI uint8_t controller_state_pose(guest_object *self, int origin, uint32_t device, void *state, uint32_t size, void *pose) {
    require(self == &system_object); native_controller_state_pose_fn fn = (native_controller_state_pose_fn)native_table(self)[35];
    if (!state || size != sizeof(guest_controller_state)) { vx_log("xrizer_guest_bridge: System019 slot35 refused size %u state %p", size, state); return 0; }
    native_controller_state n; memset(&n, 0, sizeof n);
    uint8_t r = fn(self->native, origin, device, &n, sizeof n, pose);
    copy_controller_state(state, &n); note_controller_state(35, device, size, r, &n);
    return r;
}
static WINAPI void haptic_pulse(guest_object *self, uint32_t device, uint32_t axis, uint16_t duration_us) {
    require(self == &system_object); native_haptic_fn fn = (native_haptic_fn)native_table(self)[36];
    static unsigned calls; calls++;
    if (calls <= 8 || !(calls % 1000)) vx_log("xrizer_guest_bridge: System019 slot36 device %u axis %u duration %u us (call %u)", device, axis, duration_us, calls);
    fn(self->native, device, axis, duration_us);
}
static WINAPI void tracking_space(guest_object *self, int origin) {
    require(self == &compositor); native_tracking_fn fn = (native_tracking_fn)native_table(self)[0];
    guest_tracking_space = origin;
    fn(self->native, origin);
}
typedef struct { void *handle; int32_t type, color; } guest_texture;
typedef struct { float u0, v0, u1, v1; } guest_bounds;
static WINAPI int submit(guest_object *self, int eye, const void *texture, const void *bounds, int flags) {
    require(self == &compositor);
    static unsigned noted;
    int note = noted < 4;
    if (note) {
        const guest_texture *t = texture ? VX_LOW(texture) : NULL;
        const guest_bounds *b = bounds ? VX_LOW(bounds) : NULL;
        vx_log("xrizer_guest_bridge: Submit eye %d flags %#x handle %p type %d color %d bounds %s%.3f %.3f %.3f %.3f",
               eye, flags, t ? t->handle : NULL, t ? t->type : -1, t ? t->color : -1, b ? "" : "(none) ",
               b ? b->u0 : 0.f, b ? b->v0 : 0.f, b ? b->u1 : 0.f, b ? b->v1 : 0.f);
        noted++;
    }
    native_submit_fn fn = (native_submit_fn)native_table(self)[5];
    int result = fn(self->native, eye, texture, bounds, flags);
    if (note) vx_log("xrizer_guest_bridge: Submit result %d", result);
    return result;
}
static WINAPI void handoff(guest_object *self) {
    require(self == &compositor); native_handoff_fn fn = (native_handoff_fn)native_table(self)[7]; fn(self->native);
}
// IVRCompositor_022 slot 8, GetFrameTiming(Compositor_FrameTiming *, uint32_t framesAgo) -> bool. The structure starts with its own
// m_nSize and is `#pragma pack(4)` in openvr_driver.h on every platform (its one double sits at byte 24, already aligned), so the
// Windows and Apple layouts are the same; xrizer reads that size and fills only what fits, so the guest's pointer goes through
// as it does for the pose arrays.
static WINAPI uint8_t frame_timing(guest_object *self, void *timing, uint32_t frames_ago) {
    require(self == &compositor);
    native_frame_timing_fn fn = (native_frame_timing_fn)native_table(self)[8];
    return fn(self->native, timing, frames_ago);
}
static WINAPI uint8_t can_render_scene(guest_object *self) {
    require(self == &compositor);
    native_present_fn fn = (native_present_fn)native_table(self)[24];
    return fn(self->native);
}
// ---- OpenVR 2.5.1 interfaces for Unity XRSDKOpenVR / VRChat ---------------------------------------------------------
typedef struct { float r, g, b, a; } hmd_color;
// Input*ActionData_t and InputOriginInfo_t sit outside any #pragma pack(4) block in openvr-2.5.1.h, so both xrizer's
// Rust #[repr(C)] bindings and Windows x64 use identical natural 8-byte alignment. Only InputSkeletalActionData_t differs
// in length: xrizer's struct carries a trailing uint32_t boneCount (24 bytes) while OpenVR 2.5.1 / IVRInput_010 has 16 bytes.
typedef struct { uint8_t active, p0[7]; uint64_t origin; uint8_t state, changed, p1[2]; float update_time; } guest_digital_action;
typedef struct { uint8_t active, p0[7]; uint64_t origin; float x, y, z, dx, dy, dz, update_time; uint32_t p1; } guest_analog_action;
typedef struct { uint8_t active, p0[7]; uint64_t origin; uint8_t pose[80]; } guest_pose_action;
typedef struct { uint8_t active, p0[7]; uint64_t origin; uint32_t bone_count, p1; } native_skel_action;
typedef struct { uint8_t active, p0[7]; uint64_t origin; } guest_skel_action;
typedef struct { uint64_t device_path; uint32_t device_index; char component[128]; uint32_t pad; } guest_origin_info;
_Static_assert(sizeof(guest_digital_action) == 24 && sizeof(guest_analog_action) == 48 &&
               sizeof(guest_pose_action) == 96 && sizeof(native_skel_action) == 24 &&
               sizeof(guest_skel_action) == 16 && sizeof(guest_origin_info) == 144, "IVRInput_010 structs");

// --- IVRSystem_022 (46 slots) ---
static WINAPI void sys22_0(guest_object *s, uint32_t *w, uint32_t *h) { ((void (*)(void *, uint32_t *, uint32_t *))native_table(s)[0])(s->native, w, h); }
static WINAPI matrix44 *sys22_1(guest_object *s, matrix44 *out, int eye, float nz, float fz) { *out = ((matrix44 (*)(void *, int, float, float))native_table(s)[1])(s->native, eye, nz, fz); return out; }
static WINAPI void sys22_2(guest_object *s, int eye, float *l, float *r, float *t, float *b) { ((void (*)(void *, int, float *, float *, float *, float *))native_table(s)[2])(s->native, eye, l, r, t, b); }
static WINAPI uint8_t sys22_3(guest_object *s, int eye, float u, float v, void *out) { return ((uint8_t (*)(void *, int, float, float, void *))native_table(s)[3])(s->native, eye, u, v, out); }
static WINAPI matrix34 *sys22_4(guest_object *s, matrix34 *out, int eye) { *out = ((matrix34 (*)(void *, int))native_table(s)[4])(s->native, eye); return out; }
static WINAPI uint8_t sys22_5(guest_object *s, float *sec, uint64_t *fc) { return ((uint8_t (*)(void *, float *, uint64_t *))native_table(s)[5])(s->native, sec, fc); }
static WINAPI int32_t sys22_6(guest_object *s) { (void)s; return -1; }
static WINAPI void sys22_7(guest_object *s, int32_t *ad) { ((void (*)(void *, int32_t *))native_table(s)[7])(s->native, ad); }
static WINAPI void sys22_8(guest_object *s, uint64_t *dev, int tt, void *inst) { (void)s; (void)tt; (void)inst; if (dev) *dev = 0; }
static WINAPI uint8_t sys22_9(guest_object *s) { (void)s; return 0; }
static WINAPI uint8_t sys22_10(guest_object *s, uint8_t v) { (void)s; (void)v; return 1; }
static WINAPI void sys22_11(guest_object *s, int orig, float pred, void *poses, uint32_t cnt) {
    ((void (*)(void *, int, float, void *, uint32_t))native_table(s)[11])(s->native, orig, pred, poses, cnt);
    apply_seated_poses(orig, poses, cnt, NULL, 0);
}
static WINAPI matrix34 *sys22_12(guest_object *s, matrix34 *out) { *out = ((matrix34 (*)(void *))native_table(s)[12])(s->native); return out; }
static WINAPI matrix34 *sys22_13(guest_object *s, matrix34 *out) { *out = ((matrix34 (*)(void *))native_table(s)[13])(s->native); return out; }
static WINAPI uint32_t sys22_14(guest_object *s, int cls, uint32_t *arr, uint32_t cnt, uint32_t rel) { return ((uint32_t (*)(void *, int, uint32_t *, uint32_t, uint32_t))native_table(s)[14])(s->native, cls, arr, cnt, rel); }
static WINAPI int sys22_15(guest_object *s, uint32_t dev) { return ((int (*)(void *, uint32_t))native_table(s)[15])(s->native, dev); }
static WINAPI void sys22_16(guest_object *s, void *out, const void *in, const void *xf) { ((void (*)(void *, void *, const void *, const void *))native_table(s)[16])(s->native, out, in, xf); }
static WINAPI uint32_t sys22_17(guest_object *s, int role) { return ((uint32_t (*)(void *, int))native_table(s)[17])(s->native, role); }
static WINAPI int sys22_18(guest_object *s, uint32_t dev) { return ((int (*)(void *, uint32_t))native_table(s)[18])(s->native, dev); }
static WINAPI int sys22_19(guest_object *s, uint32_t dev) { return ((int (*)(void *, uint32_t))native_table(s)[19])(s->native, dev); }
static WINAPI uint8_t sys22_20(guest_object *s, uint32_t dev) { return ((uint8_t (*)(void *, uint32_t))native_table(s)[20])(s->native, dev); }
static WINAPI uint8_t sys22_21(guest_object *s, uint32_t dev, int prop, int *err) { return ((uint8_t (*)(void *, uint32_t, int, int *))native_table(s)[21])(s->native, dev, prop, err); }
static WINAPI float sys22_22(guest_object *s, uint32_t dev, int prop, int *err) { return ((float (*)(void *, uint32_t, int, int *))native_table(s)[22])(s->native, dev, prop, err); }
static WINAPI int32_t sys22_23(guest_object *s, uint32_t dev, int prop, int *err) { return ((int32_t (*)(void *, uint32_t, int, int *))native_table(s)[23])(s->native, dev, prop, err); }
static WINAPI uint64_t sys22_24(guest_object *s, uint32_t dev, int prop, int *err) { return ((uint64_t (*)(void *, uint32_t, int, int *))native_table(s)[24])(s->native, dev, prop, err); }
static WINAPI matrix34 *sys22_25(guest_object *s, matrix34 *out, uint32_t dev, int prop, int *err) { *out = ((matrix34 (*)(void *, uint32_t, int, int *))native_table(s)[25])(s->native, dev, prop, err); return out; }
static WINAPI uint32_t sys22_26(guest_object *s, uint32_t dev, int prop, uint32_t tag, void *buf, uint32_t sz, int *err) { return ((uint32_t (*)(void *, uint32_t, int, uint32_t, void *, uint32_t, int *))native_table(s)[26])(s->native, dev, prop, tag, buf, sz, err); }
static WINAPI uint32_t sys22_27(guest_object *s, uint32_t dev, int prop, char *buf, uint32_t sz, int *err) { return ((uint32_t (*)(void *, uint32_t, int, char *, uint32_t, int *))native_table(s)[27])(s->native, dev, prop, buf, sz, err); }
static WINAPI const char *sys22_28(guest_object *s, int err) { return ((const char *(*)(void *, int))native_table(s)[28])(s->native, err); }
static WINAPI uint8_t sys22_29(guest_object *s, void *ev, uint32_t sz) {
    if (overlay_keyboard_event(ev, sz, 1)) return 1;
    _Alignas(8) unsigned char nev[60] = {0};
    uint8_t r = ((uint8_t (*)(void *, void *, uint32_t))native_table(s)[29])(s->native, ev ? nev : NULL, sz >= 20 ? sizeof nev : 0);
    if (r && ev && sz >= 20) { memcpy(ev, nev, 12); uint32_t payload = sz - 16 < 44 ? sz - 16 : 44; memcpy((unsigned char *)ev + 16, nev + 12, payload); }
    return r;
}
static WINAPI uint8_t sys22_30(guest_object *s, int orig, void *ev, uint32_t sz, void *pose) {
    if (overlay_keyboard_event(ev, sz, 1)) return 1;
    _Alignas(8) unsigned char nev[60] = {0};
    uint8_t r = ((uint8_t (*)(void *, int, void *, uint32_t, void *))native_table(s)[30])(s->native, orig, ev ? nev : NULL, sz >= 20 ? sizeof nev : 0, pose);
    if (r && ev && sz >= 20) { memcpy(ev, nev, 12); uint32_t payload = sz - 16 < 44 ? sz - 16 : 44; memcpy((unsigned char *)ev + 16, nev + 12, payload); }
    return r;
}
static WINAPI const char *sys22_31(guest_object *s, int ev) { return ((const char *(*)(void *, int))native_table(s)[31])(s->native, ev); }
static WINAPI hidden_mesh *sys22_32(guest_object *s, hidden_mesh *out, int eye, int kind) {
    hidden_mesh res = ((hidden_mesh (*)(void *, int, int))native_table(s)[32])(s->native, eye, kind);
    if (!res.triangles || !res.vertices || res.triangles > 4096 || eye < 0 || eye > 1 || kind < 0 || kind > 2) { out->vertices = NULL; out->triangles = 0; return out; }
    static float *mc22[2][3];
    size_t bytes = (size_t)res.triangles * 3 * 2 * sizeof(float);
    float *cp = malloc(bytes); if (!cp) { out->vertices = NULL; out->triangles = 0; return out; }
    memcpy(cp, res.vertices, bytes); mc22[eye][kind] = cp; out->vertices = cp; out->triangles = res.triangles; return out;
}
static WINAPI uint8_t sys22_33(guest_object *s, uint32_t dev, void *st, uint32_t sz) {
    if (!st || sz != sizeof(guest_controller_state)) return 0;
    native_controller_state ns; memset(&ns, 0, sizeof ns);
    uint8_t r = ((uint8_t (*)(void *, uint32_t, void *, uint32_t))native_table(s)[33])(s->native, dev, &ns, sizeof ns);
    copy_controller_state(st, &ns); return r;
}
static WINAPI uint8_t sys22_34(guest_object *s, int orig, uint32_t dev, void *st, uint32_t sz, void *pose) {
    if (!st || sz != sizeof(guest_controller_state)) return 0;
    native_controller_state ns; memset(&ns, 0, sizeof ns);
    uint8_t r = ((uint8_t (*)(void *, int, uint32_t, void *, uint32_t, void *))native_table(s)[34])(s->native, orig, dev, &ns, sizeof ns, pose);
    copy_controller_state(st, &ns); return r;
}
static WINAPI void sys22_35(guest_object *s, uint32_t dev, uint32_t axis, uint16_t us) { ((void (*)(void *, uint32_t, uint32_t, uint16_t))native_table(s)[35])(s->native, dev, axis, us); }
static WINAPI const char *sys22_36(guest_object *s, int id) { return ((const char *(*)(void *, int))native_table(s)[36])(s->native, id); }
static WINAPI const char *sys22_37(guest_object *s, int id) { return ((const char *(*)(void *, int))native_table(s)[37])(s->native, id); }
static WINAPI uint8_t sys22_38(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[38])(s->native); }
static WINAPI uint8_t sys22_39(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[39])(s->native); }
static WINAPI uint8_t sys22_40(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[40])(s->native); }
static WINAPI uint8_t sys22_41(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[41])(s->native); }
static WINAPI int sys22_42(guest_object *s, uint32_t dev) { (void)s; (void)dev; return 0; }
static WINAPI void sys22_43(guest_object *s) { ((void (*)(void *))native_table(s)[43])(s->native); }
static WINAPI uint32_t sys22_44(guest_object *s, char *buf, uint32_t sz) { (void)s; if (buf && sz) buf[0] = 0; return 0; }
static WINAPI const char *sys22_45(guest_object *s) { return ((const char *(*)(void *))native_table(s)[45])(s->native); }

static WINAPI void fn_sys22_0(uint32_t *w, uint32_t *h) { sys22_0(&system22_object, w, h); }
static WINAPI matrix44 *fn_sys22_1(matrix44 *o, int e, float n, float f) { return sys22_1(&system22_object, o, e, n, f); }
static WINAPI void fn_sys22_2(int e, float *l, float *r, float *t, float *b) { sys22_2(&system22_object, e, l, r, t, b); }
static WINAPI uint8_t fn_sys22_3(int e, float u, float v, void *o) { return sys22_3(&system22_object, e, u, v, o); }
static WINAPI matrix34 *fn_sys22_4(matrix34 *o, int e) { return sys22_4(&system22_object, o, e); }
static WINAPI uint8_t fn_sys22_5(float *sec, uint64_t *fc) { return sys22_5(&system22_object, sec, fc); }
static WINAPI int32_t fn_sys22_6(void) { return sys22_6(&system22_object); }
static WINAPI void fn_sys22_7(int32_t *ad) { sys22_7(&system22_object, ad); }
static WINAPI void fn_sys22_8(uint64_t *d, int t, void *i) { sys22_8(&system22_object, d, t, i); }
static WINAPI uint8_t fn_sys22_9(void) { return sys22_9(&system22_object); }
static WINAPI uint8_t fn_sys22_10(uint8_t v) { return sys22_10(&system22_object, v); }
static WINAPI void fn_sys22_11(int o, float p, void *ps, uint32_t c) { sys22_11(&system22_object, o, p, ps, c); }
static WINAPI matrix34 *fn_sys22_12(matrix34 *o) { return sys22_12(&system22_object, o); }
static WINAPI matrix34 *fn_sys22_13(matrix34 *o) { return sys22_13(&system22_object, o); }
static WINAPI uint32_t fn_sys22_14(int c, uint32_t *a, uint32_t n, uint32_t r) { return sys22_14(&system22_object, c, a, n, r); }
static WINAPI int fn_sys22_15(uint32_t d) { return sys22_15(&system22_object, d); }
static WINAPI void fn_sys22_16(void *o, const void *i, const void *x) { sys22_16(&system22_object, o, i, x); }
static WINAPI uint32_t fn_sys22_17(int r) { return sys22_17(&system22_object, r); }
static WINAPI int fn_sys22_18(uint32_t d) { return sys22_18(&system22_object, d); }
static WINAPI int fn_sys22_19(uint32_t d) { return sys22_19(&system22_object, d); }
static WINAPI uint8_t fn_sys22_20(uint32_t d) { return sys22_20(&system22_object, d); }
static WINAPI uint8_t fn_sys22_21(uint32_t d, int p, int *e) { return sys22_21(&system22_object, d, p, e); }
static WINAPI float fn_sys22_22(uint32_t d, int p, int *e) { return sys22_22(&system22_object, d, p, e); }
static WINAPI int32_t fn_sys22_23(uint32_t d, int p, int *e) { return sys22_23(&system22_object, d, p, e); }
static WINAPI uint64_t fn_sys22_24(uint32_t d, int p, int *e) { return sys22_24(&system22_object, d, p, e); }
static WINAPI matrix34 *fn_sys22_25(matrix34 *o, uint32_t d, int p, int *e) { return sys22_25(&system22_object, o, d, p, e); }
static WINAPI uint32_t fn_sys22_26(uint32_t d, int p, uint32_t t, void *b, uint32_t s, int *e) { return sys22_26(&system22_object, d, p, t, b, s, e); }
static WINAPI uint32_t fn_sys22_27(uint32_t d, int p, char *b, uint32_t s, int *e) { return sys22_27(&system22_object, d, p, b, s, e); }
static WINAPI const char *fn_sys22_28(int e) { return sys22_28(&system22_object, e); }
static WINAPI uint8_t fn_sys22_29(void *ev, uint32_t s) { return sys22_29(&system22_object, ev, s); }
static WINAPI uint8_t fn_sys22_30(int o, void *ev, uint32_t s, void *p) { return sys22_30(&system22_object, o, ev, s, p); }
static WINAPI const char *fn_sys22_31(int ev) { return sys22_31(&system22_object, ev); }
static WINAPI hidden_mesh *fn_sys22_32(hidden_mesh *o, int e, int k) { return sys22_32(&system22_object, o, e, k); }
static WINAPI uint8_t fn_sys22_33(uint32_t d, void *st, uint32_t s) { return sys22_33(&system22_object, d, st, s); }
static WINAPI uint8_t fn_sys22_34(int o, uint32_t d, void *st, uint32_t s, void *p) { return sys22_34(&system22_object, o, d, st, s, p); }
static WINAPI void fn_sys22_35(uint32_t d, uint32_t a, uint16_t u) { sys22_35(&system22_object, d, a, u); }
static WINAPI const char *fn_sys22_36(int i) { return sys22_36(&system22_object, i); }
static WINAPI const char *fn_sys22_37(int i) { return sys22_37(&system22_object, i); }
static WINAPI uint8_t fn_sys22_38(void) { return sys22_38(&system22_object); }
static WINAPI uint8_t fn_sys22_39(void) { return sys22_39(&system22_object); }
static WINAPI uint8_t fn_sys22_40(void) { return sys22_40(&system22_object); }
static WINAPI uint8_t fn_sys22_41(void) { return sys22_41(&system22_object); }
static WINAPI int fn_sys22_42(uint32_t d) { return sys22_42(&system22_object, d); }
static WINAPI void fn_sys22_43(void) { sys22_43(&system22_object); }
static WINAPI uint32_t fn_sys22_44(char *b, uint32_t s) { return sys22_44(&system22_object, b, s); }
static WINAPI const char *fn_sys22_45(void) { return sys22_45(&system22_object); }

// --- IVRCompositor_028 (52 slots; slot 6 is SubmitWithArrayIndex) ---
static WINAPI void comp28_0(guest_object *s, int orig) { guest_tracking_space = orig; ((void (*)(void *, int))native_table(s)[0])(s->native, orig); }
static WINAPI int comp28_1(guest_object *s) { return ((int (*)(void *))native_table(s)[1])(s->native); }
static WINAPI int comp28_2(guest_object *s, void *r, uint32_t rc, void *g, uint32_t gc) {
    vx_in_wait++;
    int res = ((int (*)(void *, void *, uint32_t, void *, uint32_t))native_table(s)[2])(s->native, r, rc, g, gc);
    vx_in_wait--;
    apply_seated_poses(guest_tracking_space, r, rc, g, gc);
    note_poses("Comp28 WaitGetPoses", res, r, rc);
    vx_diag_rtti_array_tick();
    return res;
}
static WINAPI int comp28_3(guest_object *s, void *r, uint32_t rc, void *g, uint32_t gc) {
    int res = ((int (*)(void *, void *, uint32_t, void *, uint32_t))native_table(s)[3])(s->native, r, rc, g, gc);
    apply_seated_poses(guest_tracking_space, r, rc, g, gc);
    return res;
}
static WINAPI int comp28_4(guest_object *s, uint32_t idx, void *r, void *g) {
    int res = ((int (*)(void *, uint32_t, void *, void *))native_table(s)[4])(s->native, idx, r, g);
    if (idx == 0) apply_seated_poses(guest_tracking_space, r, r ? 1 : 0, g, g ? 1 : 0);
    return res;
}
static const void *snap_submit_bounds(const guest_texture *t, const void *b, float out[4]) {
    if (!b || !t || !t->handle) return b;
    uint32_t w = 0, h = 0;
    if (vx_xrizer_guest_d3d_size(t->handle, &w, &h) != 0 || !w || !h) return b;
    const float *bf = (const float *)VX_LOW(b);
    float u0 = bf[0], v0 = bf[1], u1 = bf[2], v1 = bf[3];
    if (!(u0 >= 0.f && u0 <= 1.f && u1 >= 0.f && u1 <= 1.f && v0 >= 0.f && v0 <= 1.f && v1 >= 0.f && v1 <= 1.f)) return b;
    int32_t x0 = (int32_t)floor((double)u0 * (double)w + 0.5);
    int32_t x1 = (int32_t)floor((double)u1 * (double)w + 0.5);
    int32_t y0 = (int32_t)floor((double)v0 * (double)h + 0.5);
    int32_t y1 = (int32_t)floor((double)v1 * (double)h + 0.5);
    if (x0 < 0) x0 = 0;
    if (x0 > (int32_t)w) x0 = (int32_t)w;
    if (x1 < 0) x1 = 0;
    if (x1 > (int32_t)w) x1 = (int32_t)w;
    if (y0 < 0) y0 = 0;
    if (y0 > (int32_t)h) y0 = (int32_t)h;
    if (y1 < 0) y1 = 0;
    if (y1 > (int32_t)h) y1 = (int32_t)h;
    if (u0 < u1 && x1 <= x0) { if (x0 < (int32_t)w) x1 = x0 + 1; else x0 = x1 - 1; }
    if (v0 < v1 && y1 <= y0) { if (y0 < (int32_t)h) y1 = y0 + 1; else y0 = y1 - 1; }
    out[0] = (float)((double)x0 / (double)w);
    out[1] = (float)((double)y0 / (double)h);
    out[2] = (float)((double)x1 / (double)w);
    out[3] = (float)((double)y1 / (double)h);
    return out;
}
static unsigned g_comp28_eye_mask;
static WINAPI int comp28_5(guest_object *s, int eye, const void *tex, const void *b, int flags) {
    static unsigned n, trans_n;
    static int last_r = -999;
    static void *last_h = (void *)(uintptr_t)1;
    unsigned k = n++;
    const guest_texture *t = tex ? VX_LOW(tex) : NULL;
    const float *bf = b ? (const float *)VX_LOW(b) : NULL;
    if (k < 6) {
        vx_log("xrizer_guest_bridge: Comp28 Submit eye %d flags %#x handle %p type %d color %d bounds %s%.3f,%.3f..%.3f,%.3f",
               eye, flags, t ? t->handle : NULL, t ? t->type : -1, t ? t->color : -1,
               bf ? "" : "null ", bf ? bf[0] : 0.f, bf ? bf[1] : 0.f, bf ? bf[2] : 1.f, bf ? bf[3] : 1.f);
    }
    int pf = flags & ~0x38;
    float snapped[4];
    const void *sb = snap_submit_bounds(t, b, snapped);
    vx_xrizer_guest_d3d_set_slice(0);
    int r = ((int (*)(void *, int, const void *, const void *, int))native_table(s)[5])(s->native, eye, tex, sb, pf);
    if (r == 0 && (eye == 0 || eye == 1)) g_comp28_eye_mask |= (1u << eye);
    void *cur_h = t ? t->handle : NULL;
    if (k < 6 || ((r != last_r || cur_h != last_h) && trans_n++ < 64)) {
        last_r = r;
        last_h = cur_h;
        vx_log("xrizer_guest_bridge: Comp28 Submit #%u eye %d handle %p type %d color %d bounds %.3f,%.3f..%.3f,%.3f -> %d",
               k, eye, cur_h, t ? t->type : -1, t ? t->color : -1,
               bf ? bf[0] : 0.f, bf ? bf[1] : 0.f, bf ? bf[2] : 1.f, bf ? bf[3] : 1.f, r);
    }
    return r;
}
static WINAPI int comp28_6(guest_object *s, int eye, const void *tex, uint32_t slice, const void *b, int flags) {
    static unsigned n;
    unsigned k = n++;
    const guest_texture *t = tex ? VX_LOW(tex) : NULL;
    if (k < 6) {
        vx_log("xrizer_guest_bridge: Comp28 SubmitWithArrayIndex eye %d slice %u flags %#x handle %p type %d color %d", eye, slice, flags, t ? t->handle : NULL, t ? t->type : -1, t ? t->color : -1);
    }
    int pf = flags & ~0x38;
    float snapped[4];
    const void *sb = snap_submit_bounds(t, b, snapped);
    vx_xrizer_guest_d3d_set_slice(slice);
    int r = ((int (*)(void *, int, const void *, const void *, int))native_table(s)[5])(s->native, eye, tex, sb, pf);
    vx_xrizer_guest_d3d_set_slice(0);
    if (k < 6) vx_log("xrizer_guest_bridge: Comp28 SubmitWithArrayIndex eye %d slice %u -> %d", eye, slice, r);
    return r;
}
static WINAPI void comp28_7(guest_object *s) { ((void (*)(void *))native_table(s)[7])(s->native); }
static WINAPI void comp28_8(guest_object *s) {
    static unsigned skip_n;
    if (g_comp28_eye_mask != 3 && skip_n++ < 16)
        vx_log("xrizer_guest_bridge: Comp28 PostPresentHandoff with eye_mask=%u", g_comp28_eye_mask);
    g_comp28_eye_mask = 0;
    ((void (*)(void *))native_table(s)[8])(s->native);
}
static WINAPI uint8_t comp28_9(guest_object *s, void *t, uint32_t ago) { return ((uint8_t (*)(void *, void *, uint32_t))native_table(s)[9])(s->native, t, ago); }
static WINAPI uint32_t comp28_10(guest_object *s, void *t, uint32_t n) { return ((uint32_t (*)(void *, void *, uint32_t))native_table(s)[10])(s->native, t, n); }
static WINAPI float comp28_11(guest_object *s) { return ((float (*)(void *))native_table(s)[11])(s->native); }
static WINAPI void comp28_12(guest_object *s, void *st, uint32_t sz) { if (st && sz) memset(st, 0, sz); (void)s; }
static WINAPI void comp28_13(guest_object *s, float sec, float r, float g, float b, float a, uint8_t bg) {
    ((void (*)(void *, float, float, float, float, float, uint8_t))native_table(s)[13])(s->native, sec, r, g, b, a, bg);
}
static WINAPI hmd_color *comp28_14(guest_object *s, hmd_color *out, uint8_t bg) {
    *out = ((hmd_color (*)(void *, uint8_t))native_table(s)[14])(s->native, bg);
    return out;
}
static WINAPI void comp28_15(guest_object *s, float sec, uint8_t in) {
    ((void (*)(void *, float, uint8_t))native_table(s)[15])(s->native, sec, in);
}
static WINAPI float comp28_16(guest_object *s) {
    return ((float (*)(void *))native_table(s)[16])(s->native);
}
static WINAPI int comp28_17(guest_object *s, const void *t, uint32_t n) { (void)s; (void)t; (void)n; return 0; }
static WINAPI void comp28_18(guest_object *s) { (void)s; }
static WINAPI void comp28_19(guest_object *s) { (void)s; }
static WINAPI void comp28_20(guest_object *s) { (void)s; }
static WINAPI void comp28_21(guest_object *s) { (void)s; }
static WINAPI uint8_t comp28_22(guest_object *s) { (void)s; return 0; }
static WINAPI uint32_t comp28_23(guest_object *s) { return ((uint32_t (*)(void *))native_table(s)[23])(s->native); }
static WINAPI uint32_t comp28_24(guest_object *s) { return ((uint32_t (*)(void *))native_table(s)[24])(s->native); }
static WINAPI uint8_t comp28_25(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[25])(s->native); }
static WINAPI void comp28_26(guest_object *s) { (void)s; }
static WINAPI void comp28_27(guest_object *s) { (void)s; }
static WINAPI uint8_t comp28_28(guest_object *s) { (void)s; return 0; }
static WINAPI void comp28_29(guest_object *s) { (void)s; }
static WINAPI uint8_t comp28_30(guest_object *s) { (void)s; return 0; }
static WINAPI void comp28_31(guest_object *s, uint8_t o) { ((void (*)(void *, uint8_t))native_table(s)[31])(s->native, o); }
static WINAPI void comp28_32(guest_object *s) { (void)s; }
static WINAPI void comp28_33(guest_object *s, uint8_t b) {
    ((void (*)(void *, uint8_t))native_table(s)[33])(s->native, b);
}
static WINAPI int comp28_34(guest_object *s, int eye, void *dev, void **srv) { (void)s; (void)eye; (void)dev; if (srv) *srv = NULL; return 1; }
static WINAPI void comp28_35(guest_object *s, void *srv) { (void)s; (void)srv; }
static WINAPI int comp28_36(guest_object *s, int eye, uint32_t *id, void **h) { (void)s; (void)eye; if (id) *id = 0; if (h) *h = NULL; return 1; }
static WINAPI uint8_t comp28_37(guest_object *s, uint32_t id, void *h) { (void)s; (void)id; (void)h; return 0; }
static WINAPI void comp28_38(guest_object *s, void *h) { (void)s; (void)h; }
static WINAPI void comp28_39(guest_object *s, void *h) { (void)s; (void)h; }
static WINAPI uint32_t comp28_40(guest_object *s, char *b, uint32_t sz) { (void)s; if (b && sz) b[0] = 0; return 0; }
static WINAPI uint32_t comp28_41(guest_object *s, void *d, char *b, uint32_t sz) { (void)s; (void)d; if (b && sz) b[0] = 0; return 0; }
static WINAPI void comp28_42(guest_object *s, int mode) { ((void (*)(void *, int))native_table(s)[42])(s->native, mode); }
static WINAPI int comp28_43(guest_object *s) { return ((int (*)(void *))native_table(s)[43])(s->native); }
static WINAPI uint8_t comp28_44(guest_object *s) { (void)s; return 0; }
static WINAPI uint8_t comp28_45(guest_object *s) { (void)s; return 0; }
static WINAPI uint8_t comp28_46(guest_object *s) { (void)s; return 0; }
static WINAPI int comp28_47(guest_object *s, const char *p, const void *xf, const void *rs, uint32_t sz) { (void)s; (void)p; (void)xf; (void)rs; (void)sz; return 0; }
static WINAPI void comp28_48(guest_object *s) { (void)s; }
static WINAPI uint8_t comp28_49(guest_object *s, void *res, uint32_t sz) { (void)s; if (res && sz) memset(res, 0, sz); return 0; }
static WINAPI int comp28_50(guest_object *s, uint32_t *rp, uint32_t *gp) { (void)s; if (rp) *rp = 0; if (gp) *gp = 0; return 0; }
static WINAPI int comp28_51(guest_object *s, uint32_t pid, void *poses, uint32_t cnt) { (void)pid; return comp28_3(s, poses, cnt, NULL, 0); }

static WINAPI void fn_comp28_0(int o) { comp28_0(&comp28_object, o); }
static WINAPI int fn_comp28_1(void) { return comp28_1(&comp28_object); }
static WINAPI int fn_comp28_2(void *r, uint32_t rc, void *g, uint32_t gc) { return comp28_2(&comp28_object, r, rc, g, gc); }
static WINAPI int fn_comp28_3(void *r, uint32_t rc, void *g, uint32_t gc) { return comp28_3(&comp28_object, r, rc, g, gc); }
static WINAPI int fn_comp28_4(uint32_t i, void *r, void *g) { return comp28_4(&comp28_object, i, r, g); }
static WINAPI int fn_comp28_5(int e, const void *t, const void *b, int f) { return comp28_5(&comp28_object, e, t, b, f); }
static WINAPI int fn_comp28_6(int e, const void *t, uint32_t sl, const void *b, int f) { return comp28_6(&comp28_object, e, t, sl, b, f); }
static WINAPI void fn_comp28_7(void) { comp28_7(&comp28_object); }
static WINAPI void fn_comp28_8(void) { comp28_8(&comp28_object); }
static WINAPI uint8_t fn_comp28_9(void *t, uint32_t a) { return comp28_9(&comp28_object, t, a); }
static WINAPI uint32_t fn_comp28_10(void *t, uint32_t n) { return comp28_10(&comp28_object, t, n); }
static WINAPI float fn_comp28_11(void) { return comp28_11(&comp28_object); }
static WINAPI void fn_comp28_12(void *st, uint32_t sz) { comp28_12(&comp28_object, st, sz); }
static WINAPI void fn_comp28_13(float s, float r, float g, float b, float a, uint8_t bg) { comp28_13(&comp28_object, s, r, g, b, a, bg); }
static WINAPI hmd_color *fn_comp28_14(hmd_color *o, uint8_t bg) { return comp28_14(&comp28_object, o, bg); }
static WINAPI void fn_comp28_15(float s, uint8_t i) { comp28_15(&comp28_object, s, i); }
static WINAPI float fn_comp28_16(void) { return comp28_16(&comp28_object); }
static WINAPI int fn_comp28_17(const void *t, uint32_t n) { return comp28_17(&comp28_object, t, n); }
static WINAPI void fn_comp28_18(void) { comp28_18(&comp28_object); }
static WINAPI void fn_comp28_19(void) { comp28_19(&comp28_object); }
static WINAPI void fn_comp28_20(void) { comp28_20(&comp28_object); }
static WINAPI void fn_comp28_21(void) { comp28_21(&comp28_object); }
static WINAPI uint8_t fn_comp28_22(void) { return comp28_22(&comp28_object); }
static WINAPI uint32_t fn_comp28_23(void) { return comp28_23(&comp28_object); }
static WINAPI uint32_t fn_comp28_24(void) { return comp28_24(&comp28_object); }
static WINAPI uint8_t fn_comp28_25(void) { return comp28_25(&comp28_object); }
static WINAPI void fn_comp28_26(void) { comp28_26(&comp28_object); }
static WINAPI void fn_comp28_27(void) { comp28_27(&comp28_object); }
static WINAPI uint8_t fn_comp28_28(void) { return comp28_28(&comp28_object); }
static WINAPI void fn_comp28_29(void) { comp28_29(&comp28_object); }
static WINAPI uint8_t fn_comp28_30(void) { return comp28_30(&comp28_object); }
static WINAPI void fn_comp28_31(uint8_t o) { comp28_31(&comp28_object, o); }
static WINAPI void fn_comp28_32(void) { comp28_32(&comp28_object); }
static WINAPI void fn_comp28_33(uint8_t b) { comp28_33(&comp28_object, b); }
static WINAPI int fn_comp28_34(int e, void *d, void **srv) { return comp28_34(&comp28_object, e, d, srv); }
static WINAPI void fn_comp28_35(void *srv) { comp28_35(&comp28_object, srv); }
static WINAPI int fn_comp28_36(int e, uint32_t *i, void **h) { return comp28_36(&comp28_object, e, i, h); }
static WINAPI uint8_t fn_comp28_37(uint32_t i, void *h) { return comp28_37(&comp28_object, i, h); }
static WINAPI void fn_comp28_38(void *h) { comp28_38(&comp28_object, h); }
static WINAPI void fn_comp28_39(void *h) { comp28_39(&comp28_object, h); }
static WINAPI uint32_t fn_comp28_40(char *b, uint32_t s) { return comp28_40(&comp28_object, b, s); }
static WINAPI uint32_t fn_comp28_41(void *d, char *b, uint32_t s) { return comp28_41(&comp28_object, d, b, s); }
static WINAPI void fn_comp28_42(int m) { comp28_42(&comp28_object, m); }
static WINAPI int fn_comp28_43(void) { return comp28_43(&comp28_object); }
static WINAPI uint8_t fn_comp28_44(void) { return comp28_44(&comp28_object); }
static WINAPI uint8_t fn_comp28_45(void) { return comp28_45(&comp28_object); }
static WINAPI uint8_t fn_comp28_46(void) { return comp28_46(&comp28_object); }
static WINAPI int fn_comp28_47(const char *p, const void *x, const void *r, uint32_t s) { return comp28_47(&comp28_object, p, x, r, s); }
static WINAPI void fn_comp28_48(void) { comp28_48(&comp28_object); }
static WINAPI uint8_t fn_comp28_49(void *r, uint32_t s) { return comp28_49(&comp28_object, r, s); }
static WINAPI int fn_comp28_50(uint32_t *rp, uint32_t *gp) { return comp28_50(&comp28_object, rp, gp); }
static WINAPI int fn_comp28_51(uint32_t pid, void *p, uint32_t c) { return comp28_51(&comp28_object, pid, p, c); }

// --- IVRChaperone_004 (9 slots) ---
static WINAPI int chap_0(guest_object *s) { return ((int (*)(void *))native_table(s)[0])(s->native); }
static WINAPI uint8_t chap_1(guest_object *s, float *x, float *z) { return ((uint8_t (*)(void *, float *, float *))native_table(s)[1])(s->native, x, z); }
static WINAPI uint8_t chap_2(guest_object *s, void *rect) { return ((uint8_t (*)(void *, void *))native_table(s)[2])(s->native, rect); }
static WINAPI void chap_3(guest_object *s) { (void)s; }
static WINAPI void chap_4(guest_object *s, const hmd_color *c) { (void)s; (void)c; }
static WINAPI void chap_5(guest_object *s, void *arr, int n, float d, void *cam) { (void)s; (void)arr; (void)n; (void)d; (void)cam; }
static WINAPI uint8_t chap_6(guest_object *s) { (void)s; return 0; }
static WINAPI void chap_7(guest_object *s, uint8_t f) { (void)s; (void)f; }
static WINAPI void chap_8(guest_object *s, int orig) { (void)s; if (orig == 0) { seated_reset_pending = 1; vx_log("xrizer_guest_bridge: Chaperone ResetZeroPose(Seated)"); } }
static WINAPI int fn_chap_0(void) { return chap_0(&chap_object); }
static WINAPI uint8_t fn_chap_1(float *x, float *z) { return chap_1(&chap_object, x, z); }
static WINAPI uint8_t fn_chap_2(void *r) { return chap_2(&chap_object, r); }
static WINAPI void fn_chap_3(void) { chap_3(&chap_object); }
static WINAPI void fn_chap_4(const hmd_color *c) { chap_4(&chap_object, c); }
static WINAPI void fn_chap_5(void *a, int n, float d, void *c) { chap_5(&chap_object, a, n, d, c); }
static WINAPI uint8_t fn_chap_6(void) { return chap_6(&chap_object); }
static WINAPI void fn_chap_7(uint8_t f) { chap_7(&chap_object, f); }
static WINAPI void fn_chap_8(int o) { chap_8(&chap_object, o); }

// --- IVROverlayView_003 (4 slots, safe stubs) ---
static WINAPI int ovview_0(guest_object *s, uint64_t h, void *d, void *v, uint32_t sz) { (void)s; (void)h; (void)d; (void)v; (void)sz; return 23; }
static WINAPI int ovview_1(guest_object *s, void *v) { (void)s; (void)v; return 0; }
static WINAPI void ovview_2(guest_object *s, uint64_t h, const void *e) { (void)s; (void)h; (void)e; }
static WINAPI uint8_t ovview_3(guest_object *s, uint64_t h) { (void)s; (void)h; return 0; }
static WINAPI int fn_ovview_0(uint64_t h, void *d, void *v, uint32_t sz) { return ovview_0(&ovview_object, h, d, v, sz); }
static WINAPI int fn_ovview_1(void *v) { return ovview_1(&ovview_object, v); }
static WINAPI void fn_ovview_2(uint64_t h, const void *e) { ovview_2(&ovview_object, h, e); }
static WINAPI uint8_t fn_ovview_3(uint64_t h) { return ovview_3(&ovview_object, h); }

// --- IVROverlay_027 (77 slots: safe non-crashing stubs; keyboard slots wired) ---
static WINAPI int ov27_stub_err(void) { return 23; }
static WINAPI uint8_t ov27_stub_false(void) { return 0; }
static WINAPI int ov27_show_kbd(guest_object *s, int im, int lm, uint32_t flags, const char *desc, uint32_t maxc, const char *ex, uint64_t user) {
    (void)s; (void)im; (void)flags; overlay_keyboard_show(desc, ex, maxc, lm, user, 1, "IVROverlay_027::ShowKeyboard"); return 0;
}
static WINAPI int fn_ov27_show_kbd(int im, int lm, uint32_t flags, const char *desc, uint32_t maxc, const char *ex, uint64_t user) {
    return ov27_show_kbd(&ov27_object, im, lm, flags, desc, maxc, ex, user);
}
static WINAPI uint32_t ov27_get_kbd_text(guest_object *s, char *buf, uint32_t cap) {
    (void)s; uint32_t len = 0; pthread_mutex_lock(&overlay_kbd.lock);
    if (buf && cap) { snprintf(buf, cap, "%s", overlay_kbd.text); len = (uint32_t)strlen(buf); }
    pthread_mutex_unlock(&overlay_kbd.lock); return len;
}
static WINAPI uint32_t fn_ov27_get_kbd_text(char *buf, uint32_t cap) { return ov27_get_kbd_text(&ov27_object, buf, cap); }
static WINAPI void ov27_hide_kbd(guest_object *s) { (void)s; overlay_keyboard_hide(); }
static WINAPI void fn_ov27_hide_kbd(void) { overlay_keyboard_hide(); }

// --- IVRInput_010 (30 slots, Windows pack(8) <-> Apple pack(4) + Windows->Unix manifest path) ---
static WINAPI int inp_0(guest_object *s, const char *path) {
    char upath[4096];
    const char *use = (path && vx_unix_path(path, upath, sizeof upath)) ? upath : path;
    int r = ((int (*)(void *, const char *))native_table(s)[0])(s->native, use);
    vx_log("xrizer_guest_bridge: IVRInput_010::SetActionManifestPath('%s' -> '%s') = %d", path ? path : "", use ? use : "", r);
    return r;
}
static WINAPI int inp_1(guest_object *s, const char *name, uint64_t *h) { return ((int (*)(void *, const char *, uint64_t *))native_table(s)[1])(s->native, name, h); }
static WINAPI int inp_2(guest_object *s, const char *name, uint64_t *h) { return ((int (*)(void *, const char *, uint64_t *))native_table(s)[2])(s->native, name, h); }
static WINAPI int inp_3(guest_object *s, const char *path, uint64_t *h) { return ((int (*)(void *, const char *, uint64_t *))native_table(s)[3])(s->native, path, h); }
static WINAPI int inp_4(guest_object *s, void *sets, uint32_t sz, uint32_t cnt) { return ((int (*)(void *, void *, uint32_t, uint32_t))native_table(s)[4])(s->native, sets, sz, cnt); }
static WINAPI int inp_5(guest_object *s, uint64_t act, void *out, uint32_t sz, uint64_t restrict_dev) {
    if (!out || sz < sizeof(guest_digital_action)) return 2;
    return ((int (*)(void *, uint64_t, void *, uint32_t, uint64_t))native_table(s)[5])(s->native, act, out, (uint32_t)sizeof(guest_digital_action), restrict_dev);
}
static WINAPI int inp_6(guest_object *s, uint64_t act, void *out, uint32_t sz, uint64_t restrict_dev) {
    if (!out || sz < sizeof(guest_analog_action)) return 2;
    return ((int (*)(void *, uint64_t, void *, uint32_t, uint64_t))native_table(s)[6])(s->native, act, out, (uint32_t)sizeof(guest_analog_action), restrict_dev);
}
static WINAPI int inp_7(guest_object *s, uint64_t act, int orig, float pred, void *out, uint32_t sz, uint64_t restrict_dev) {
    if (!out || sz < sizeof(guest_pose_action)) return 2;
    int r = ((int (*)(void *, uint64_t, int, float, void *, uint32_t, uint64_t))native_table(s)[7])(s->native, act, orig, pred, out, (uint32_t)sizeof(guest_pose_action), restrict_dev);
    apply_seated_poses(orig, ((guest_pose_action *)out)->pose, 1, NULL, 0);
    return r;
}
static WINAPI int inp_8(guest_object *s, uint64_t act, int orig, void *out, uint32_t sz, uint64_t restrict_dev) {
    if (!out || sz < sizeof(guest_pose_action)) return 2;
    int r = ((int (*)(void *, uint64_t, int, void *, uint32_t, uint64_t))native_table(s)[8])(s->native, act, orig, out, (uint32_t)sizeof(guest_pose_action), restrict_dev);
    apply_seated_poses(orig, ((guest_pose_action *)out)->pose, 1, NULL, 0);
    return r;
}
static WINAPI int inp_9(guest_object *s, uint64_t act, void *out, uint32_t sz) {
    if (!out || sz < sizeof(guest_skel_action)) return 2;
    native_skel_action n; memset(&n, 0, sizeof n);
    int r = ((int (*)(void *, uint64_t, void *, uint32_t))native_table(s)[9])(s->native, act, &n, (uint32_t)sizeof n);
    memcpy(out, &n, sz < sizeof n ? sz : sizeof n);
    return r;
}
static WINAPI int inp_10(guest_object *s, int *dom) { return ((int (*)(void *, int *))native_table(s)[10])(s->native, dom); }
static WINAPI int inp_11(guest_object *s, int dom) { return ((int (*)(void *, int))native_table(s)[11])(s->native, dom); }
static WINAPI int inp_12(guest_object *s, uint64_t act, uint32_t *cnt) { return ((int (*)(void *, uint64_t, uint32_t *))native_table(s)[12])(s->native, act, cnt); }
static WINAPI int inp_13(guest_object *s, uint64_t act, int32_t *p, uint32_t cnt) { return ((int (*)(void *, uint64_t, int32_t *, uint32_t))native_table(s)[13])(s->native, act, p, cnt); }
static WINAPI int inp_14(guest_object *s, uint64_t act, int32_t idx, char *buf, uint32_t sz) { return ((int (*)(void *, uint64_t, int32_t, char *, uint32_t))native_table(s)[14])(s->native, act, idx, buf, sz); }
static WINAPI int inp_15(guest_object *s, uint64_t act, int ts, int rp, void *arr, uint32_t cnt) { return ((int (*)(void *, uint64_t, int, int, void *, uint32_t))native_table(s)[15])(s->native, act, ts, rp, arr, cnt); }
static WINAPI int inp_16(guest_object *s, uint64_t act, int *lvl) { return ((int (*)(void *, uint64_t, int *))native_table(s)[16])(s->native, act, lvl); }
static WINAPI int inp_17(guest_object *s, uint64_t act, int ts, int mr, void *arr, uint32_t cnt) { return ((int (*)(void *, uint64_t, int, int, void *, uint32_t))native_table(s)[17])(s->native, act, ts, mr, arr, cnt); }
static WINAPI int inp_18(guest_object *s, uint64_t act, int st, void *out) { return ((int (*)(void *, uint64_t, int, void *))native_table(s)[18])(s->native, act, st, out); }
static WINAPI int inp_19(guest_object *s, uint64_t act, int mr, void *buf, uint32_t sz, uint32_t *req) { (void)s; (void)act; (void)mr; (void)buf; (void)sz; if (req) *req = 0; return 13; }
static WINAPI int inp_20(guest_object *s, const void *buf, uint32_t sz, int ts, void *arr, uint32_t cnt) { (void)s; (void)buf; (void)sz; (void)ts; (void)arr; (void)cnt; return 13; }
static WINAPI int inp_21(guest_object *s, uint64_t act, float st, float dur, float freq, float amp, uint64_t rd) { return ((int (*)(void *, uint64_t, float, float, float, float, uint64_t))native_table(s)[21])(s->native, act, st, dur, freq, amp, rd); }
static WINAPI int inp_22(guest_object *s, uint64_t set, uint64_t act, uint64_t *out, uint32_t cnt) { return ((int (*)(void *, uint64_t, uint64_t, uint64_t *, uint32_t))native_table(s)[22])(s->native, set, act, out, cnt); }
static WINAPI int inp_23(guest_object *s, uint64_t orig, char *buf, uint32_t sz, int32_t sec) { return ((int (*)(void *, uint64_t, char *, uint32_t, int32_t))native_table(s)[23])(s->native, orig, buf, sz, sec); }
static WINAPI int inp_24(guest_object *s, uint64_t orig, void *out, uint32_t sz) {
    if (!out || sz < sizeof(guest_origin_info)) return 2;
    return ((int (*)(void *, uint64_t, void *, uint32_t))native_table(s)[24])(s->native, orig, out, (uint32_t)sizeof(guest_origin_info));
}
static WINAPI int inp_25(guest_object *s, uint64_t act, void *out, uint32_t sz, uint32_t cnt, uint32_t *ret) { return ((int (*)(void *, uint64_t, void *, uint32_t, uint32_t, uint32_t *))native_table(s)[25])(s->native, act, out, sz, cnt, ret); }
static WINAPI int inp_26(guest_object *s, uint64_t set, uint64_t act) { (void)s; (void)set; (void)act; return 0; }
static WINAPI int inp_27(guest_object *s, void *sets, uint32_t sz, uint32_t cnt, uint64_t orig) { (void)s; (void)sets; (void)sz; (void)cnt; (void)orig; return 0; }
static WINAPI uint8_t inp_28(guest_object *s) { return ((uint8_t (*)(void *))native_table(s)[28])(s->native); }
static WINAPI int inp_29(guest_object *s, const char *k, uint64_t set, uint64_t dev, uint8_t desk) { (void)s; (void)k; (void)set; (void)dev; (void)desk; return 0; }

static WINAPI int fn_inp_0(const char *p) { return inp_0(&input10_object, p); }
static WINAPI int fn_inp_1(const char *n, uint64_t *h) { return inp_1(&input10_object, n, h); }
static WINAPI int fn_inp_2(const char *n, uint64_t *h) { return inp_2(&input10_object, n, h); }
static WINAPI int fn_inp_3(const char *p, uint64_t *h) { return inp_3(&input10_object, p, h); }
static WINAPI int fn_inp_4(void *s, uint32_t z, uint32_t c) { return inp_4(&input10_object, s, z, c); }
static WINAPI int fn_inp_5(uint64_t a, void *o, uint32_t z, uint64_t r) { return inp_5(&input10_object, a, o, z, r); }
static WINAPI int fn_inp_6(uint64_t a, void *o, uint32_t z, uint64_t r) { return inp_6(&input10_object, a, o, z, r); }
static WINAPI int fn_inp_7(uint64_t a, int o, float p, void *d, uint32_t z, uint64_t r) { return inp_7(&input10_object, a, o, p, d, z, r); }
static WINAPI int fn_inp_8(uint64_t a, int o, void *d, uint32_t z, uint64_t r) { return inp_8(&input10_object, a, o, d, z, r); }
static WINAPI int fn_inp_9(uint64_t a, void *o, uint32_t z) { return inp_9(&input10_object, a, o, z); }
static WINAPI int fn_inp_10(int *d) { return inp_10(&input10_object, d); }
static WINAPI int fn_inp_11(int d) { return inp_11(&input10_object, d); }
static WINAPI int fn_inp_12(uint64_t a, uint32_t *c) { return inp_12(&input10_object, a, c); }
static WINAPI int fn_inp_13(uint64_t a, int32_t *p, uint32_t c) { return inp_13(&input10_object, a, p, c); }
static WINAPI int fn_inp_14(uint64_t a, int32_t i, char *b, uint32_t z) { return inp_14(&input10_object, a, i, b, z); }
static WINAPI int fn_inp_15(uint64_t a, int t, int r, void *ar, uint32_t c) { return inp_15(&input10_object, a, t, r, ar, c); }
static WINAPI int fn_inp_16(uint64_t a, int *l) { return inp_16(&input10_object, a, l); }
static WINAPI int fn_inp_17(uint64_t a, int t, int m, void *ar, uint32_t c) { return inp_17(&input10_object, a, t, m, ar, c); }
static WINAPI int fn_inp_18(uint64_t a, int st, void *o) { return inp_18(&input10_object, a, st, o); }
static WINAPI int fn_inp_19(uint64_t a, int m, void *b, uint32_t z, uint32_t *r) { return inp_19(&input10_object, a, m, b, z, r); }
static WINAPI int fn_inp_20(const void *b, uint32_t z, int t, void *ar, uint32_t c) { return inp_20(&input10_object, b, z, t, ar, c); }
static WINAPI int fn_inp_21(uint64_t a, float st, float du, float fr, float am, uint64_t r) { return inp_21(&input10_object, a, st, du, fr, am, r); }
static WINAPI int fn_inp_22(uint64_t s, uint64_t a, uint64_t *o, uint32_t c) { return inp_22(&input10_object, s, a, o, c); }
static WINAPI int fn_inp_23(uint64_t o, char *b, uint32_t z, int32_t sc) { return inp_23(&input10_object, o, b, z, sc); }
static WINAPI int fn_inp_24(uint64_t o, void *d, uint32_t z) { return inp_24(&input10_object, o, d, z); }
static WINAPI int fn_inp_25(uint64_t a, void *o, uint32_t z, uint32_t c, uint32_t *r) { return inp_25(&input10_object, a, o, z, c, r); }
static WINAPI int fn_inp_26(uint64_t s, uint64_t a) { return inp_26(&input10_object, s, a); }
static WINAPI int fn_inp_27(void *s, uint32_t z, uint32_t c, uint64_t o) { return inp_27(&input10_object, s, z, c, o); }
static WINAPI uint8_t fn_inp_28(void) { return inp_28(&input10_object); }
static WINAPI int fn_inp_29(const char *k, uint64_t s, uint64_t d, uint8_t dk) { return inp_29(&input10_object, k, s, d, dk); }

// --- IVRSettings_003 (11 slots; Sync removed compared to 002) ---
static WINAPI const char *set3_0(guest_object *s, int e) { return ((const char *(*)(void *, int))native_table(s)[0])(s->native, e); }
static WINAPI void set3_1(guest_object *s, const char *sec, const char *k, uint8_t v, int *e) { ((void (*)(void *, const char *, const char *, uint8_t, int *))native_table(s)[1])(s->native, sec, k, v, e); }
static WINAPI void set3_2(guest_object *s, const char *sec, const char *k, int32_t v, int *e) { ((void (*)(void *, const char *, const char *, int32_t, int *))native_table(s)[2])(s->native, sec, k, v, e); }
static WINAPI void set3_3(guest_object *s, const char *sec, const char *k, float v, int *e) { ((void (*)(void *, const char *, const char *, float, int *))native_table(s)[3])(s->native, sec, k, v, e); }
static WINAPI void set3_4(guest_object *s, const char *sec, const char *k, const char *v, int *e) { ((void (*)(void *, const char *, const char *, const char *, int *))native_table(s)[4])(s->native, sec, k, v, e); }
static WINAPI uint8_t set3_5(guest_object *s, const char *sec, const char *k, int *e) { return ((uint8_t (*)(void *, const char *, const char *, int *))native_table(s)[5])(s->native, sec, k, e); }
static WINAPI int32_t set3_6(guest_object *s, const char *sec, const char *k, int *e) { return ((int32_t (*)(void *, const char *, const char *, int *))native_table(s)[6])(s->native, sec, k, e); }
static WINAPI float set3_7(guest_object *s, const char *sec, const char *k, int *e) { return ((float (*)(void *, const char *, const char *, int *))native_table(s)[7])(s->native, sec, k, e); }
static WINAPI void set3_8(guest_object *s, const char *sec, const char *k, char *v, uint32_t sz, int *e) { ((void (*)(void *, const char *, const char *, char *, uint32_t, int *))native_table(s)[8])(s->native, sec, k, v, sz, e); }
static WINAPI void set3_9(guest_object *s, const char *sec, int *e) { ((void (*)(void *, const char *, int *))native_table(s)[9])(s->native, sec, e); }
static WINAPI void set3_10(guest_object *s, const char *sec, const char *k, int *e) { ((void (*)(void *, const char *, const char *, int *))native_table(s)[10])(s->native, sec, k, e); }
static WINAPI const char *fn_set3_0(int e) { return set3_0(&settings3_object, e); }
static WINAPI void fn_set3_1(const char *s, const char *k, uint8_t v, int *e) { set3_1(&settings3_object, s, k, v, e); }
static WINAPI void fn_set3_2(const char *s, const char *k, int32_t v, int *e) { set3_2(&settings3_object, s, k, v, e); }
static WINAPI void fn_set3_3(const char *s, const char *k, float v, int *e) { set3_3(&settings3_object, s, k, v, e); }
static WINAPI void fn_set3_4(const char *s, const char *k, const char *v, int *e) { set3_4(&settings3_object, s, k, v, e); }
static WINAPI uint8_t fn_set3_5(const char *s, const char *k, int *e) { return set3_5(&settings3_object, s, k, e); }
static WINAPI int32_t fn_set3_6(const char *s, const char *k, int *e) { return set3_6(&settings3_object, s, k, e); }
static WINAPI float fn_set3_7(const char *s, const char *k, int *e) { return set3_7(&settings3_object, s, k, e); }
static WINAPI void fn_set3_8(const char *s, const char *k, char *v, uint32_t sz, int *e) { set3_8(&settings3_object, s, k, v, sz, e); }
static WINAPI void fn_set3_9(const char *s, int *e) { set3_9(&settings3_object, s, e); }
static WINAPI void fn_set3_10(const char *s, const char *k, int *e) { set3_10(&settings3_object, s, k, e); }

// --- IVRApplications_007 (30 slots, safe stubs / manifest forwarders) ---
static WINAPI int apps7_0(guest_object *s, const char *p, uint8_t tmp) { (void)s; (void)p; (void)tmp; return 0; }
static WINAPI int apps7_1(guest_object *s, const char *p) { (void)s; (void)p; return 0; }
static WINAPI uint8_t apps7_2(guest_object *s, const char *k) { (void)s; (void)k; return 0; }
static WINAPI uint32_t apps7_3(guest_object *s) { (void)s; return 0; }
static WINAPI int apps7_4(guest_object *s, uint32_t i, char *b, uint32_t z) { (void)s; (void)i; if (b && z) b[0] = 0; return 100; }
static WINAPI int apps7_5(guest_object *s, uint32_t pid, char *b, uint32_t z) { (void)s; (void)pid; if (b && z) snprintf(b, z, "application.generated.unity.vrchat.exe"); return 0; }
static WINAPI int apps7_ok(void) { return 0; }
static WINAPI uint32_t apps7_zero(void) { return 0; }
static WINAPI const char *apps7_empty(void) { return ""; }
static WINAPI int fn_apps7_0(const char *p, uint8_t t) { return apps7_0(&apps7_object, p, t); }
static WINAPI int fn_apps7_1(const char *p) { return apps7_1(&apps7_object, p); }
static WINAPI uint8_t fn_apps7_2(const char *k) { return apps7_2(&apps7_object, k); }
static WINAPI uint32_t fn_apps7_3(void) { return apps7_3(&apps7_object); }
static WINAPI int fn_apps7_4(uint32_t i, char *b, uint32_t z) { return apps7_4(&apps7_object, i, b, z); }
static WINAPI int fn_apps7_5(uint32_t pid, char *b, uint32_t z) { return apps7_5(&apps7_object, pid, b, z); }

// --- IVRRenderModels_006 (19 slots, OpenVR 2.5.1, inserts GetComponentStateForDevicePath at slot 13) ---
static void rm6_free_model(void *unused, void *native) { (void)unused; ((void (*)(void *, void *))native_table(&rm6_object)[1])(rm6_object.native, native); }
static void rm6_free_tex(void *unused, void *native) { (void)unused; ((void (*)(void *, void *))native_table(&rm6_object)[3])(rm6_object.native, native); }
static WINAPI int32_t rm6_0(guest_object *s, const char *name, void **pp) {
    void *np = NULL; int32_t r = ((int32_t (*)(void *, const char *, void **))native_table(s)[0])(s->native, name, &np);
    if (np && pp) *pp = rm_wrap(np, 0);
    return r;
}
static WINAPI void rm6_1(guest_object *s, void *p) { (void)s; if (p) rm_free(p, 0, rm6_free_model); }
static WINAPI int32_t rm6_2(guest_object *s, int32_t id, void **pp) {
    void *np = NULL; int32_t r = ((int32_t (*)(void *, int32_t, void **))native_table(s)[2])(s->native, id, &np);
    if (np && pp) *pp = rm_wrap(np, 1);
    return r;
}
static WINAPI void rm6_3(guest_object *s, void *p) { (void)s; if (p) rm_free(p, 1, rm6_free_tex); }
static WINAPI int32_t rm6_4(guest_object *s, int32_t id, void *dev, void **pp) { return ((int32_t (*)(void *, int32_t, void *, void **))native_table(s)[4])(s->native, id, dev, pp); }
static WINAPI int32_t rm6_5(guest_object *s, int32_t id, void *dst) { return ((int32_t (*)(void *, int32_t, void *))native_table(s)[5])(s->native, id, dst); }
static WINAPI void rm6_6(guest_object *s, void *p) { (void)s; (void)p; }
static WINAPI uint32_t rm6_7(guest_object *s, uint32_t i, char *b, uint32_t z) { return ((uint32_t (*)(void *, uint32_t, char *, uint32_t))native_table(s)[7])(s->native, i, b, z); }
static WINAPI uint32_t rm6_8(guest_object *s) { return ((uint32_t (*)(void *))native_table(s)[8])(s->native); }
static WINAPI uint32_t rm6_9(guest_object *s, const char *n) { return ((uint32_t (*)(void *, const char *))native_table(s)[9])(s->native, n); }
static WINAPI uint32_t rm6_10(guest_object *s, const char *n, uint32_t i, char *b, uint32_t z) { return ((uint32_t (*)(void *, const char *, uint32_t, char *, uint32_t))native_table(s)[10])(s->native, n, i, b, z); }
static WINAPI uint64_t rm6_11(guest_object *s, const char *n, const char *c) { return ((uint64_t (*)(void *, const char *, const char *))native_table(s)[11])(s->native, n, c); }
static WINAPI uint32_t rm6_12(guest_object *s, const char *n, const char *c, char *b, uint32_t z) { return ((uint32_t (*)(void *, const char *, const char *, char *, uint32_t))native_table(s)[12])(s->native, n, c, b, z); }
static WINAPI uint8_t rm6_13(guest_object *s, const char *n, const char *c, uint64_t dev, const void *m, void *st) { return ((uint8_t (*)(void *, const char *, const char *, uint64_t, const void *, void *))native_table(s)[13])(s->native, n, c, dev, m, st); }
static WINAPI uint8_t rm6_14(guest_object *s, const char *n, const char *c, const void *cs, const void *m, void *st) {
    native_controller_state ns; if (cs) controller_state_to_native(&ns, (const guest_controller_state *)cs);
    return ((uint8_t (*)(void *, const char *, const char *, const void *, const void *, void *))native_table(s)[14])(s->native, n, c, cs ? (const void *)&ns : NULL, m, st);
}
static WINAPI uint8_t rm6_15(guest_object *s, const char *n, const char *c) { return ((uint8_t (*)(void *, const char *, const char *))native_table(s)[15])(s->native, n, c); }
static WINAPI uint32_t rm6_16(guest_object *s, const char *n, char *b, uint32_t z, int32_t *e) { (void)s; (void)n; if (e) *e = 200; if (b && z) b[0] = 0; return 0; }
static WINAPI uint32_t rm6_17(guest_object *s, const char *n, char *b, uint32_t z, int32_t *e) { (void)s; (void)n; if (e) *e = 200; if (b && z) b[0] = 0; return 0; }
static WINAPI const char *rm6_18(guest_object *s, int32_t e) { return ((const char *(*)(void *, int32_t))native_table(s)[18])(s->native, e); }
static WINAPI int32_t fn_rm6_0(const char *n, void **pp) { return rm6_0(&rm6_object, n, pp); }
static WINAPI void fn_rm6_1(void *p) { rm6_1(&rm6_object, p); }
static WINAPI int32_t fn_rm6_2(int32_t id, void **pp) { return rm6_2(&rm6_object, id, pp); }
static WINAPI void fn_rm6_3(void *p) { rm6_3(&rm6_object, p); }
static WINAPI int32_t fn_rm6_4(int32_t id, void *d, void **pp) { return rm6_4(&rm6_object, id, d, pp); }
static WINAPI int32_t fn_rm6_5(int32_t id, void *d) { return rm6_5(&rm6_object, id, d); }
static WINAPI void fn_rm6_6(void *p) { rm6_6(&rm6_object, p); }
static WINAPI uint32_t fn_rm6_7(uint32_t i, char *b, uint32_t z) { return rm6_7(&rm6_object, i, b, z); }
static WINAPI uint32_t fn_rm6_8(void) { return rm6_8(&rm6_object); }
static WINAPI uint32_t fn_rm6_9(const char *n) { return rm6_9(&rm6_object, n); }
static WINAPI uint32_t fn_rm6_10(const char *n, uint32_t i, char *b, uint32_t z) { return rm6_10(&rm6_object, n, i, b, z); }
static WINAPI uint64_t fn_rm6_11(const char *n, const char *c) { return rm6_11(&rm6_object, n, c); }
static WINAPI uint32_t fn_rm6_12(const char *n, const char *c, char *b, uint32_t z) { return rm6_12(&rm6_object, n, c, b, z); }
static WINAPI uint8_t fn_rm6_13(const char *n, const char *c, uint64_t d, const void *m, void *st) { return rm6_13(&rm6_object, n, c, d, m, st); }
static WINAPI uint8_t fn_rm6_14(const char *n, const char *c, const void *cs, const void *m, void *st) { return rm6_14(&rm6_object, n, c, cs, m, st); }
static WINAPI uint8_t fn_rm6_15(const char *n, const char *c) { return rm6_15(&rm6_object, n, c); }
static WINAPI uint32_t fn_rm6_16(const char *n, char *b, uint32_t z, int32_t *e) { return rm6_16(&rm6_object, n, b, z, e); }
static WINAPI uint32_t fn_rm6_17(const char *n, char *b, uint32_t z, int32_t *e) { return rm6_17(&rm6_object, n, b, z, e); }
static WINAPI const char *fn_rm6_18(int32_t e) { return rm6_18(&rm6_object, e); }

// --- IVRScreenshots_001 (7 slots, safe stubs so SteamVR_Render.OnSteamVRInitialized succeeds) ---
static WINAPI int ss1_0(guest_object *s, uint32_t *h, int t, const char *p, const char *v) { (void)s; (void)t; (void)p; (void)v; if (h) *h = 0; return 1; }
static WINAPI int ss1_1(guest_object *s, const int *types, int n) { (void)s; (void)types; (void)n; return 0; }
static WINAPI int ss1_2(guest_object *s, uint32_t h, int *e) { (void)s; (void)h; if (e) *e = 0; return 0; }
static WINAPI uint32_t ss1_3(guest_object *s, uint32_t h, int ft, char *b, uint32_t sz, int *e) { (void)s; (void)h; (void)ft; if (b && sz) b[0] = 0; if (e) *e = 1; return 0; }
static WINAPI int ss1_4(guest_object *s, uint32_t h, float pr) { (void)s; (void)h; (void)pr; return 0; }
static WINAPI int ss1_5(guest_object *s, uint32_t *h, const char *p, const char *v) { (void)s; (void)p; (void)v; if (h) *h = 0; return 1; }
static WINAPI int ss1_6(guest_object *s, uint32_t h, int t, const char *p, const char *v) { (void)s; (void)h; (void)t; (void)p; (void)v; return 1; }
static WINAPI int fn_ss1_0(uint32_t *h, int t, const char *p, const char *v) { return ss1_0(&ss1_object, h, t, p, v); }
static WINAPI int fn_ss1_1(const int *types, int n) { return ss1_1(&ss1_object, types, n); }
static WINAPI int fn_ss1_2(uint32_t h, int *e) { return ss1_2(&ss1_object, h, e); }
static WINAPI uint32_t fn_ss1_3(uint32_t h, int ft, char *b, uint32_t sz, int *e) { return ss1_3(&ss1_object, h, ft, b, sz, e); }
static WINAPI int fn_ss1_4(uint32_t h, float pr) { return ss1_4(&ss1_object, h, pr); }
static WINAPI int fn_ss1_5(uint32_t *h, const char *p, const char *v) { return ss1_5(&ss1_object, h, p, v); }
static WINAPI int fn_ss1_6(uint32_t h, int t, const char *p, const char *v) { return ss1_6(&ss1_object, h, t, p, v); }

// --- OpenVR 2.15.6 delta slots (IVRSystem_026, IVRCompositor_029, IVROverlay_028) ---
static WINAPI uint8_t sys26_compute_distortion_set(guest_object *s, int eye, int ch, uint8_t ndc, uint32_t n, const void *in, void *out) {
    (void)s; (void)eye; (void)ch; (void)ndc; (void)n; (void)in; (void)out; return 0;
}
static WINAPI uint8_t fn_sys26_compute_distortion_set(int eye, int ch, uint8_t ndc, uint32_t n, const void *in, void *out) {
    return sys26_compute_distortion_set(&system26_object, eye, ch, ndc, n, in, out);
}
static WINAPI uint8_t sys26_poll_event_pose_ov(guest_object *s, int orig, void *ev, uint32_t sz, void *pose, uint64_t *ov) {
    if (ov) *ov = 0;
    return sys22_30(s, orig, ev, sz, pose);
}
static WINAPI uint8_t fn_sys26_poll_event_pose_ov(int orig, void *ev, uint32_t sz, void *pose, uint64_t *ov) {
    return sys26_poll_event_pose_ov(&system26_object, orig, ev, sz, pose, ov);
}
static WINAPI uint8_t sys26_foveation_center(guest_object *s, void *left, void *right) {
    (void)s; (void)left; (void)right; return 0;
}
static WINAPI uint8_t fn_sys26_foveation_center(void *left, void *right) {
    return sys26_foveation_center(&system26_object, left, right);
}
static WINAPI uint8_t sys26_foveation_proj(guest_object *s, const void *proj, void *ndc) {
    (void)s; (void)proj; (void)ndc; return 0;
}
static WINAPI uint8_t fn_sys26_foveation_proj(const void *proj, void *ndc) {
    return sys26_foveation_proj(&system26_object, proj, ndc);
}
static WINAPI int sys26_set_sdk_version(guest_object *s, uint32_t maj, uint32_t min, uint32_t build) {
    (void)s; (void)maj; (void)min; (void)build; return 0;
}
static WINAPI int fn_sys26_set_sdk_version(uint32_t maj, uint32_t min, uint32_t build) {
    return sys26_set_sdk_version(&system26_object, maj, min, build);
}
static WINAPI int comp29_get_submit_texture(guest_object *s, void *out_tex, uint8_t *needs_flush, int usage,
                                            const void *tex, const void *bounds, int flags) {
    (void)s; (void)out_tex; (void)needs_flush; (void)usage; (void)tex; (void)bounds; (void)flags;
    return 100; // VRCompositorError_IncompatibleVersion (matches xrizer)
}
static WINAPI int fn_comp29_get_submit_texture(void *out_tex, uint8_t *needs_flush, int usage,
                                               const void *tex, const void *bounds, int flags) {
    return comp29_get_submit_texture(&comp29_object, out_tex, needs_flush, usage, tex, bounds, flags);
}

static void openvr2_install(void) {
    void *s22[46] = { sys22_0,sys22_1,sys22_2,sys22_3,sys22_4,sys22_5,sys22_6,sys22_7,sys22_8,sys22_9,sys22_10,sys22_11,sys22_12,sys22_13,sys22_14,sys22_15,sys22_16,sys22_17,sys22_18,sys22_19,sys22_20,sys22_21,sys22_22,sys22_23,sys22_24,sys22_25,sys22_26,sys22_27,sys22_28,sys22_29,sys22_30,sys22_31,sys22_32,sys22_33,sys22_34,sys22_35,sys22_36,sys22_37,sys22_38,sys22_39,sys22_40,sys22_41,sys22_42,sys22_43,sys22_44,sys22_45 };
    void *fs22[46] = { fn_sys22_0,fn_sys22_1,fn_sys22_2,fn_sys22_3,fn_sys22_4,fn_sys22_5,fn_sys22_6,fn_sys22_7,fn_sys22_8,fn_sys22_9,fn_sys22_10,fn_sys22_11,fn_sys22_12,fn_sys22_13,fn_sys22_14,fn_sys22_15,fn_sys22_16,fn_sys22_17,fn_sys22_18,fn_sys22_19,fn_sys22_20,fn_sys22_21,fn_sys22_22,fn_sys22_23,fn_sys22_24,fn_sys22_25,fn_sys22_26,fn_sys22_27,fn_sys22_28,fn_sys22_29,fn_sys22_30,fn_sys22_31,fn_sys22_32,fn_sys22_33,fn_sys22_34,fn_sys22_35,fn_sys22_36,fn_sys22_37,fn_sys22_38,fn_sys22_39,fn_sys22_40,fn_sys22_41,fn_sys22_42,fn_sys22_43,fn_sys22_44,fn_sys22_45 };
    memcpy(system22_table, s22, sizeof s22); memcpy(system22_fns, fs22, sizeof fs22);
    void *c28[52] = { comp28_0,comp28_1,comp28_2,comp28_3,comp28_4,comp28_5,comp28_6,comp28_7,comp28_8,comp28_9,comp28_10,comp28_11,comp28_12,comp28_13,comp28_14,comp28_15,comp28_16,comp28_17,comp28_18,comp28_19,comp28_20,comp28_21,comp28_22,comp28_23,comp28_24,comp28_25,comp28_26,comp28_27,comp28_28,comp28_29,comp28_30,comp28_31,comp28_32,comp28_33,comp28_34,comp28_35,comp28_36,comp28_37,comp28_38,comp28_39,comp28_40,comp28_41,comp28_42,comp28_43,comp28_44,comp28_45,comp28_46,comp28_47,comp28_48,comp28_49,comp28_50,comp28_51 };
    void *fc28[52] = { fn_comp28_0,fn_comp28_1,fn_comp28_2,fn_comp28_3,fn_comp28_4,fn_comp28_5,fn_comp28_6,fn_comp28_7,fn_comp28_8,fn_comp28_9,fn_comp28_10,fn_comp28_11,fn_comp28_12,fn_comp28_13,fn_comp28_14,fn_comp28_15,fn_comp28_16,fn_comp28_17,fn_comp28_18,fn_comp28_19,fn_comp28_20,fn_comp28_21,fn_comp28_22,fn_comp28_23,fn_comp28_24,fn_comp28_25,fn_comp28_26,fn_comp28_27,fn_comp28_28,fn_comp28_29,fn_comp28_30,fn_comp28_31,fn_comp28_32,fn_comp28_33,fn_comp28_34,fn_comp28_35,fn_comp28_36,fn_comp28_37,fn_comp28_38,fn_comp28_39,fn_comp28_40,fn_comp28_41,fn_comp28_42,fn_comp28_43,fn_comp28_44,fn_comp28_45,fn_comp28_46,fn_comp28_47,fn_comp28_48,fn_comp28_49,fn_comp28_50,fn_comp28_51 };
    memcpy(comp28_table, c28, sizeof c28); memcpy(comp28_fns, fc28, sizeof fc28);
    void *ch[9] = { chap_0,chap_1,chap_2,chap_3,chap_4,chap_5,chap_6,chap_7,chap_8 };
    void *fch[9] = { fn_chap_0,fn_chap_1,fn_chap_2,fn_chap_3,fn_chap_4,fn_chap_5,fn_chap_6,fn_chap_7,fn_chap_8 };
    memcpy(chap_table, ch, sizeof ch); memcpy(chap_fns, fch, sizeof fch);
    ovview_table[0] = ovview_0; ovview_table[1] = ovview_1; ovview_table[2] = ovview_2; ovview_table[3] = ovview_3;
    ovview_fns[0] = fn_ovview_0; ovview_fns[1] = fn_ovview_1; ovview_fns[2] = fn_ovview_2; ovview_fns[3] = fn_ovview_3;
    for (int i = 0; i < 77; i++) { ov27_table[i] = ov27_stub_err; ov27_fns[i] = ov27_stub_err; }
    ov27_table[42] = ov27_stub_false; ov27_fns[42] = ov27_stub_false;
    ov27_table[44] = ov27_stub_false; ov27_fns[44] = ov27_stub_false;
    ov27_table[49] = ov27_stub_false; ov27_fns[49] = ov27_stub_false;
    ov27_table[50] = ov27_stub_false; ov27_fns[50] = ov27_stub_false;
    ov27_table[61] = ov27_stub_false; ov27_fns[61] = ov27_stub_false;
    ov27_table[62] = ov27_stub_false; ov27_fns[62] = ov27_stub_false;
    ov27_table[67] = ov27_show_kbd; ov27_fns[67] = fn_ov27_show_kbd;
    ov27_table[69] = ov27_get_kbd_text; ov27_fns[69] = fn_ov27_get_kbd_text;
    ov27_table[70] = ov27_hide_kbd; ov27_fns[70] = fn_ov27_hide_kbd;
    void *in10[30] = { inp_0,inp_1,inp_2,inp_3,inp_4,inp_5,inp_6,inp_7,inp_8,inp_9,inp_10,inp_11,inp_12,inp_13,inp_14,inp_15,inp_16,inp_17,inp_18,inp_19,inp_20,inp_21,inp_22,inp_23,inp_24,inp_25,inp_26,inp_27,inp_28,inp_29 };
    void *fin10[30] = { fn_inp_0,fn_inp_1,fn_inp_2,fn_inp_3,fn_inp_4,fn_inp_5,fn_inp_6,fn_inp_7,fn_inp_8,fn_inp_9,fn_inp_10,fn_inp_11,fn_inp_12,fn_inp_13,fn_inp_14,fn_inp_15,fn_inp_16,fn_inp_17,fn_inp_18,fn_inp_19,fn_inp_20,fn_inp_21,fn_inp_22,fn_inp_23,fn_inp_24,fn_inp_25,fn_inp_26,fn_inp_27,fn_inp_28,fn_inp_29 };
    memcpy(input10_table, in10, sizeof in10); memcpy(input10_fns, fin10, sizeof fin10);
    void *st3[11] = { set3_0,set3_1,set3_2,set3_3,set3_4,set3_5,set3_6,set3_7,set3_8,set3_9,set3_10 };
    void *fst3[11] = { fn_set3_0,fn_set3_1,fn_set3_2,fn_set3_3,fn_set3_4,fn_set3_5,fn_set3_6,fn_set3_7,fn_set3_8,fn_set3_9,fn_set3_10 };
    memcpy(settings3_table, st3, sizeof st3); memcpy(settings3_fns, fst3, sizeof fst3);
    for (int i = 0; i < 30; i++) { apps7_table[i] = apps7_ok; apps7_fns[i] = apps7_ok; }
    apps7_table[0] = apps7_0; apps7_table[1] = apps7_1; apps7_table[2] = apps7_2; apps7_table[3] = apps7_3; apps7_table[4] = apps7_4; apps7_table[5] = apps7_5;
    apps7_fns[0] = fn_apps7_0; apps7_fns[1] = fn_apps7_1; apps7_fns[2] = fn_apps7_2; apps7_fns[3] = fn_apps7_3; apps7_fns[4] = fn_apps7_4; apps7_fns[5] = fn_apps7_5;
    apps7_table[12] = apps7_zero; apps7_fns[12] = apps7_zero; apps7_table[13] = apps7_empty; apps7_fns[13] = apps7_empty;
    apps7_table[14] = apps7_zero; apps7_fns[14] = apps7_zero; apps7_table[15] = apps7_zero; apps7_fns[15] = apps7_zero;
    apps7_table[16] = apps7_zero; apps7_fns[16] = apps7_zero; apps7_table[18] = apps7_zero; apps7_fns[18] = apps7_zero;
    apps7_table[20] = apps7_zero; apps7_fns[20] = apps7_zero; apps7_table[21] = apps7_zero; apps7_fns[21] = apps7_zero;
    apps7_table[22] = apps7_zero; apps7_fns[22] = apps7_zero; apps7_table[23] = apps7_zero; apps7_fns[23] = apps7_zero;
    apps7_table[27] = apps7_empty; apps7_fns[27] = apps7_empty; apps7_table[29] = apps7_zero; apps7_fns[29] = apps7_zero;
    void *r6[19] = { rm6_0,rm6_1,rm6_2,rm6_3,rm6_4,rm6_5,rm6_6,rm6_7,rm6_8,rm6_9,rm6_10,rm6_11,rm6_12,rm6_13,rm6_14,rm6_15,rm6_16,rm6_17,rm6_18 };
    void *fr6[19] = { fn_rm6_0,fn_rm6_1,fn_rm6_2,fn_rm6_3,fn_rm6_4,fn_rm6_5,fn_rm6_6,fn_rm6_7,fn_rm6_8,fn_rm6_9,fn_rm6_10,fn_rm6_11,fn_rm6_12,fn_rm6_13,fn_rm6_14,fn_rm6_15,fn_rm6_16,fn_rm6_17,fn_rm6_18 };
    memcpy(rm6_table, r6, sizeof r6); memcpy(rm6_fns, fr6, sizeof fr6);
    void *ss[7] = { ss1_0,ss1_1,ss1_2,ss1_3,ss1_4,ss1_5,ss1_6 };
    void *fss[7] = { fn_ss1_0,fn_ss1_1,fn_ss1_2,fn_ss1_3,fn_ss1_4,fn_ss1_5,fn_ss1_6 };
    memcpy(ss1_table, ss, sizeof ss); memcpy(ss1_fns, fss, sizeof fss);
    // IVRSystem_026 (51 slots): IVRSystem_022 with insertions at 4, 32, 35, 36, 50.
    for (int i = 0; i < 4; i++) { system26_table[i] = system22_table[i]; system26_fns[i] = system22_fns[i]; }
    system26_table[4] = sys26_compute_distortion_set; system26_fns[4] = fn_sys26_compute_distortion_set;
    for (int i = 4; i <= 30; i++) { system26_table[i + 1] = system22_table[i]; system26_fns[i + 1] = system22_fns[i]; }
    system26_table[32] = sys26_poll_event_pose_ov; system26_fns[32] = fn_sys26_poll_event_pose_ov;
    system26_table[33] = system22_table[31]; system26_fns[33] = system22_fns[31];
    system26_table[34] = system22_table[32]; system26_fns[34] = system22_fns[32];
    system26_table[35] = sys26_foveation_center; system26_fns[35] = fn_sys26_foveation_center;
    system26_table[36] = sys26_foveation_proj; system26_fns[36] = fn_sys26_foveation_proj;
    for (int i = 33; i <= 45; i++) { system26_table[i + 4] = system22_table[i]; system26_fns[i + 4] = system22_fns[i]; }
    system26_table[50] = sys26_set_sdk_version; system26_fns[50] = fn_sys26_set_sdk_version;
    // IVRCompositor_029 (53 slots): IVRCompositor_028 with GetSubmitTexture inserted at slot 5.
    for (int i = 0; i < 5; i++) { comp29_table[i] = comp28_table[i]; comp29_fns[i] = comp28_fns[i]; }
    comp29_table[5] = comp29_get_submit_texture; comp29_fns[5] = fn_comp29_get_submit_texture;
    for (int i = 5; i < 52; i++) { comp29_table[i + 1] = comp28_table[i]; comp29_fns[i + 1] = comp28_fns[i]; }
    // IVROverlay_028 (82 slots): safe stubs + keyboard slots wired.
    for (int i = 0; i < 82; i++) { ov28_table[i] = ov27_stub_err; ov28_fns[i] = ov27_stub_err; }
    ov28_table[45] = ov27_stub_false; ov28_fns[45] = ov27_stub_false;
    ov28_table[48] = ov27_stub_false; ov28_fns[48] = ov27_stub_false;
    ov28_table[53] = ov27_stub_false; ov28_fns[53] = ov27_stub_false;
    ov28_table[54] = ov27_stub_false; ov28_fns[54] = ov27_stub_false;
    ov28_table[68] = ov27_stub_false; ov28_fns[68] = ov27_stub_false;
    ov28_table[69] = ov27_stub_false; ov28_fns[69] = ov27_stub_false;
    ov28_table[74] = ov27_show_kbd; ov28_fns[74] = fn_ov27_show_kbd;
    ov28_table[76] = ov27_get_kbd_text; ov28_fns[76] = fn_ov27_get_kbd_text;
    ov28_table[77] = ov27_hide_kbd; ov28_fns[77] = fn_ov27_hide_kbd;
}

void *vx_xrizer_guest_core(void *native_core) {
    if (!native_core || core.native || initialized || consumed) return NULL;
    consumed = 1;
    core_table[0] = unsupported_core_0;
    core_table[1] = unsupported_core_1;
    core_table[2] = unsupported_core_2;
    core_table[3] = unsupported_core_3;
    core_table[4] = unsupported_core_4;
    core_table[5] = unsupported_core_5;
    core_table[6] = unsupported_core_6;
    system_table[0] = unsupported_system_0;
    system_table[1] = unsupported_system_1;
    system_table[2] = unsupported_system_2;
    system_table[3] = unsupported_system_3;
    system_table[4] = unsupported_system_4;
    system_table[5] = unsupported_system_5;
    system_table[6] = unsupported_system_6;
    system_table[7] = unsupported_system_7;
    system_table[8] = unsupported_system_8;
    system_table[9] = unsupported_system_9;
    system_table[10] = unsupported_system_10;
    system_table[11] = unsupported_system_11;
    system_table[12] = unsupported_system_12;
    system_table[13] = unsupported_system_13;
    system_table[14] = unsupported_system_14;
    system_table[15] = unsupported_system_15;
    system_table[16] = unsupported_system_16;
    system_table[17] = unsupported_system_17;
    system_table[18] = unsupported_system_18;
    system_table[19] = unsupported_system_19;
    system_table[20] = unsupported_system_20;
    system_table[21] = unsupported_system_21;
    system_table[22] = unsupported_system_22;
    system_table[23] = unsupported_system_23;
    system_table[24] = unsupported_system_24;
    system_table[25] = unsupported_system_25;
    system_table[26] = unsupported_system_26;
    system_table[27] = unsupported_system_27;
    system_table[28] = unsupported_system_28;
    system_table[29] = unsupported_system_29;
    system_table[30] = unsupported_system_30;
    system_table[31] = unsupported_system_31;
    system_table[32] = unsupported_system_32;
    system_table[33] = unsupported_system_33;
    system_table[34] = unsupported_system_34;
    system_table[35] = unsupported_system_35;
    system_table[36] = unsupported_system_36;
    system_table[37] = unsupported_system_37;
    system_table[38] = unsupported_system_38;
    system_table[39] = unsupported_system_39;
    system_table[40] = unsupported_system_40;
    system_table[41] = unsupported_system_41;
    system_table[42] = unsupported_system_42;
    system_table[43] = unsupported_system_43;
    system_table[44] = unsupported_system_44;
    system_table[45] = unsupported_system_45;
    system_table[46] = unsupported_system_46;
    system_table[47] = unsupported_system_47;
    compositor_table[0] = unsupported_compositor_0;
    compositor_table[1] = unsupported_compositor_1;
    compositor_table[2] = unsupported_compositor_2;
    compositor_table[3] = unsupported_compositor_3;
    compositor_table[4] = unsupported_compositor_4;
    compositor_table[5] = unsupported_compositor_5;
    compositor_table[6] = unsupported_compositor_6;
    compositor_table[7] = unsupported_compositor_7;
    compositor_table[8] = unsupported_compositor_8;
    compositor_table[9] = unsupported_compositor_9;
    compositor_table[10] = unsupported_compositor_10;
    compositor_table[11] = unsupported_compositor_11;
    compositor_table[12] = unsupported_compositor_12;
    compositor_table[13] = unsupported_compositor_13;
    compositor_table[14] = unsupported_compositor_14;
    compositor_table[15] = unsupported_compositor_15;
    compositor_table[16] = unsupported_compositor_16;
    compositor_table[17] = unsupported_compositor_17;
    compositor_table[18] = unsupported_compositor_18;
    compositor_table[19] = unsupported_compositor_19;
    compositor_table[20] = unsupported_compositor_20;
    compositor_table[21] = unsupported_compositor_21;
    compositor_table[22] = unsupported_compositor_22;
    compositor_table[23] = unsupported_compositor_23;
    compositor_table[24] = unsupported_compositor_24;
    compositor_table[25] = unsupported_compositor_25;
    compositor_table[26] = unsupported_compositor_26;
    compositor_table[27] = unsupported_compositor_27;
    compositor_table[28] = unsupported_compositor_28;
    compositor_table[29] = unsupported_compositor_29;
    compositor_table[30] = unsupported_compositor_30;
    compositor_table[31] = unsupported_compositor_31;
    compositor_table[32] = unsupported_compositor_32;
    compositor_table[33] = unsupported_compositor_33;
    compositor_table[34] = unsupported_compositor_34;
    compositor_table[35] = unsupported_compositor_35;
    compositor_table[36] = unsupported_compositor_36;
    compositor_table[37] = unsupported_compositor_37;
    compositor_table[38] = unsupported_compositor_38;
    compositor_table[39] = unsupported_compositor_39;
    compositor_table[40] = unsupported_compositor_40;
    compositor_table[41] = unsupported_compositor_41;
    compositor_table[42] = unsupported_compositor_42;
    compositor_table[43] = unsupported_compositor_43;
    system_fns[0] = unsupported_fns_0;
    system_fns[1] = unsupported_fns_1;
    system_fns[2] = unsupported_fns_2;
    system_fns[3] = unsupported_fns_3;
    system_fns[4] = unsupported_fns_4;
    system_fns[5] = unsupported_fns_5;
    system_fns[6] = unsupported_fns_6;
    system_fns[7] = unsupported_fns_7;
    system_fns[8] = unsupported_fns_8;
    system_fns[9] = unsupported_fns_9;
    system_fns[10] = unsupported_fns_10;
    system_fns[11] = unsupported_fns_11;
    system_fns[12] = unsupported_fns_12;
    system_fns[13] = unsupported_fns_13;
    system_fns[14] = unsupported_fns_14;
    system_fns[15] = unsupported_fns_15;
    system_fns[16] = unsupported_fns_16;
    system_fns[17] = unsupported_fns_17;
    system_fns[18] = unsupported_fns_18;
    system_fns[19] = unsupported_fns_19;
    system_fns[20] = unsupported_fns_20;
    system_fns[21] = unsupported_fns_21;
    system_fns[22] = unsupported_fns_22;
    system_fns[23] = unsupported_fns_23;
    system_fns[24] = unsupported_fns_24;
    system_fns[25] = unsupported_fns_25;
    system_fns[26] = unsupported_fns_26;
    system_fns[27] = unsupported_fns_27;
    system_fns[28] = unsupported_fns_28;
    system_fns[29] = unsupported_fns_29;
    system_fns[30] = unsupported_fns_30;
    system_fns[31] = unsupported_fns_31;
    system_fns[32] = unsupported_fns_32;
    system_fns[33] = unsupported_fns_33;
    system_fns[34] = unsupported_fns_34;
    system_fns[35] = unsupported_fns_35;
    system_fns[36] = unsupported_fns_36;
    system_fns[37] = unsupported_fns_37;
    system_fns[38] = unsupported_fns_38;
    system_fns[39] = unsupported_fns_39;
    system_fns[40] = unsupported_fns_40;
    system_fns[41] = unsupported_fns_41;
    system_fns[42] = unsupported_fns_42;
    system_fns[43] = unsupported_fns_43;
    system_fns[44] = unsupported_fns_44;
    system_fns[45] = unsupported_fns_45;
    system_fns[46] = unsupported_fns_46;
    core_table[0] = core_init; core_table[1] = core_cleanup; core_table[2] = core_version; core_table[3] = core_interface; core_table[4] = core_present;
    system_table[0] = render_size; system_table[1] = member_projection; system_table[2] = projection_raw; system_table[4] = member_transform;
    system_table[7] = dxgi_output; system_table[18] = controller_index; system_table[19] = controller_role; system_table[28] = string_property; system_table[30] = poll_event; system_table[33] = hidden_area_mesh; system_table[39] = input_available;
    system_table[20] = device_class; system_table[21] = device_connected; system_table[22] = bool_property; system_table[23] = float_property;
    system_table[24] = int32_property; system_table[25] = uint64_property; system_table[34] = controller_state;
    system_table[35] = controller_state_pose; system_table[36] = haptic_pulse;
    compositor_table[0] = tracking_space; compositor_table[2] = wait_poses; compositor_table[3] = last_poses; compositor_table[4] = one_pose; compositor_table[5] = submit; compositor_table[7] = handoff; compositor_table[8] = frame_timing; compositor_table[24] = can_render_scene;
    for (int i = 0; i < 44; i++) compositor_fns[i] = compositor_table[i];
    compositor_fns[0] = fntable_tracking_space; compositor_fns[1] = fntable_get_tracking_space;
    compositor_fns[2] = fntable_wait_poses; compositor_fns[3] = fntable_last_poses; compositor_fns[4] = fntable_one_pose;
    compositor_fns[5] = fntable_submit; compositor_fns[6] = fntable_clear_last_submitted_frame; compositor_fns[7] = fntable_handoff;
    compositor_fns[8] = fntable_frame_timing; compositor_fns[12] = fntable_fade_to_color; compositor_fns[14] = fntable_fade_grid;
    compositor_fns[24] = fntable_can_render_scene; compositor_fns[30] = fntable_force_interleaved_reprojection;
    compositor_fns[32] = fntable_suspend_rendering; compositor_fns[41] = fntable_set_explicit_timing_mode;
    compositor_fns[42] = fntable_submit_explicit_timing_data;
    system_fns[0] = fntable_render_size; system_fns[1] = fntable_projection; system_fns[2] = fntable_raw; system_fns[4] = fntable_transform;
    system_fns[7] = fntable_dxgi_output; system_fns[18] = fntable_controller_index; system_fns[19] = fntable_controller_role;
    system_fns[20] = fntable_device_class; system_fns[21] = fntable_device_connected; system_fns[22] = fntable_bool_property;
    system_fns[23] = fntable_float_property; system_fns[24] = fntable_int32_property; system_fns[25] = fntable_uint64_property;
    system_fns[28] = fntable_string_property; system_fns[30] = fntable_poll_event; system_fns[33] = fntable_hidden_area_mesh;
    system_fns[11] = fntable_get_device_to_absolute_tracking_pose; system_fns[12] = fntable_reset_seated_zero_pose;
    system_fns[34] = fntable_controller_state; system_fns[35] = fntable_controller_state_pose; system_fns[36] = fntable_haptic_pulse;
    system_fns[39] = fntable_input_available; system_fns[44] = fntable_acknowledge_quit_exiting;
    system_fns[46] = fntable_get_runtime_version;
    overlay_install(); rendermodels_install(); settings_install(); openvr2_install();
    cleaned = 0; core.native = native_core; return &core;
}
int vx_xrizer_guest_init(int type, const char *startup) {
    if (!core.native || initialized) return 1;
    return core_init(&core, type, startup);
}
int vx_xrizer_guest_cleanup(void) {
    if (!core.native || !initialized) return -1;
    core_cleanup(&core); return 0;
}
int vx_xrizer_guest_version(const char *name) {
    if (!core.native || !name) return 106;
    return core_version(&core, name);
}
void *vx_xrizer_guest_interface(const char *name, int *error) {
    if (!core.native || !initialized || !name) { if (error) *error = 106; return NULL; }
    return core_interface(&core, name, error);
}
const char *vx_xrizer_guest_error_description(int error) {
    if (!core.native) return NULL;
    native_error_fn fn = (native_error_fn)native_table(&core)[5];
    return fn(core.native, error);
}
int vx_xrizer_guest_reset(void) {
    if (initialized || !core.native) return -1;
    core.native = NULL; cleaned = 0; return 0;
}
#ifdef __aarch64__
#include "thunks/xrizer_guest_bridge.c.inc"
#endif
