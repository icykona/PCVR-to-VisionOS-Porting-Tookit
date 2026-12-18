// d3dcompiler_47.dll (and _46/_43): D3DReflect over DXBC RDEF/ISGN/OSGN/PCSG chunks.
// Clean-room parser for the binary DXBC container format (no HLSL compiler).
#include "vx.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define S_OK 0
#define E_FAIL ((LONG)0x80004005u)
#define E_INVALIDARG ((LONG)0x80070057u)
#define E_NOINTERFACE ((LONG)0x80004002u)
#define E_OUTOFMEMORY ((LONG)0x8007000Eu)

static inline uint16_t rd16(const uint8_t *p, size_t len, size_t off) {
    if (off + 2 > len) return 0;
    return (uint16_t)p[off] | ((uint16_t)p[off + 1] << 8);
}
static inline uint32_t rd32(const uint8_t *p, size_t len, size_t off) {
    if (off + 4 > len) return 0;
    return (uint32_t)p[off] | ((uint32_t)p[off + 1] << 8) |
           ((uint32_t)p[off + 2] << 16) | ((uint32_t)p[off + 3] << 24);
}
static const char *rd_cstr(const uint8_t *p, size_t len, size_t off) {
    if (!off || off >= len) return "";
    if (!memchr(p + off, 0, len - off)) return "";
    return (const char *)(p + off);
}

// ABI-exact D3D11 reflection structs (x86-64 Windows).
typedef struct {
    uint32_t Version;
    const char *Creator;
    uint32_t Flags;
    uint32_t ConstantBuffers;
    uint32_t BoundResources;
    uint32_t InputParameters;
    uint32_t OutputParameters;
    uint32_t InstructionCount;
    uint32_t TempRegisterCount;
    uint32_t TempArrayCount;
    uint32_t DefCount;
    uint32_t DclCount;
    uint32_t TextureNormalInstructions;
    uint32_t TextureLoadInstructions;
    uint32_t TextureCompInstructions;
    uint32_t TextureBiasInstructions;
    uint32_t TextureGradientInstructions;
    uint32_t FloatInstructionCount;
    uint32_t IntInstructionCount;
    uint32_t UintInstructionCount;
    uint32_t StaticFlowControlCount;
    uint32_t DynamicFlowControlCount;
    uint32_t MacroInstructionCount;
    uint32_t ArrayInstructionCount;
    uint32_t CutInstructionCount;
    uint32_t EmitInstructionCount;
    uint32_t GSOutputTopology;
    uint32_t GSMaxOutputVertexCount;
    uint32_t InputPrimitive;
    uint32_t PatchConstantParameters;
    uint32_t cGSInstanceCount;
    uint32_t cControlPoints;
    uint32_t HSOutputPrimitive;
    uint32_t HSPartitioning;
    uint32_t TessellatorDomain;
    uint32_t cBarrierInstructions;
    uint32_t cInterlockedInstructions;
    uint32_t cTextureStoreInstructions;
} VX_D3D11_SHADER_DESC;

typedef struct {
    const char *Name;
    uint32_t StartOffset;
    uint32_t Size;
    uint32_t uFlags;
    void *DefaultValue;
    uint32_t StartTexture;
    uint32_t TextureSize;
    uint32_t StartSampler;
    uint32_t SamplerSize;
} VX_D3D11_SHADER_VARIABLE_DESC;

typedef struct {
    uint32_t Class;
    uint32_t Type;
    uint32_t Rows;
    uint32_t Columns;
    uint32_t Elements;
    uint32_t Members;
    uint32_t Offset;
    const char *Name;
} VX_D3D11_SHADER_TYPE_DESC;

typedef struct {
    const char *Name;
    uint32_t Type;
    uint32_t Variables;
    uint32_t Size;
    uint32_t uFlags;
} VX_D3D11_SHADER_BUFFER_DESC;

typedef struct {
    const char *Name;
    uint32_t Type;
    uint32_t BindPoint;
    uint32_t BindCount;
    uint32_t uFlags;
    uint32_t ReturnType;
    uint32_t Dimension;
    uint32_t NumSamples;
} VX_D3D11_SHADER_INPUT_BIND_DESC;

typedef struct {
    const char *SemanticName;
    uint32_t SemanticIndex;
    uint32_t Register;
    uint32_t SystemValueType;
    uint32_t ComponentType;
    uint8_t Mask;
    uint8_t ReadWriteMask;
    uint32_t Stream;
    uint32_t MinPrecision;
} VX_D3D11_SIGNATURE_PARAMETER_DESC;

typedef struct vx_refl vx_refl;
typedef struct vx_refl_cb vx_refl_cb;
typedef struct vx_refl_var vx_refl_var;
typedef struct vx_refl_type vx_refl_type;

struct vx_refl_type {
    void **vtbl;
    VX_D3D11_SHADER_TYPE_DESC desc;
    vx_refl_type *members;
    const char **member_names;
};

struct vx_refl_var {
    void **vtbl;
    VX_D3D11_SHADER_VARIABLE_DESC desc;
    vx_refl_type type;
    vx_refl_cb *parent_cb;
};

struct vx_refl_cb {
    void **vtbl;
    VX_D3D11_SHADER_BUFFER_DESC desc;
    vx_refl_var *vars;
    uint32_t nvars;
};

struct vx_refl {
    void **vtbl;
    int32_t ref;
    uint8_t *blob;
    size_t blob_len;
    VX_D3D11_SHADER_DESC desc;
    vx_refl_cb *cbs;
    uint32_t ncbs;
    VX_D3D11_SHADER_INPUT_BIND_DESC *res;
    uint32_t nres;
    VX_D3D11_SIGNATURE_PARAMETER_DESC *inputs;
    uint32_t ninputs;
    VX_D3D11_SIGNATURE_PARAMETER_DESC *outputs;
    uint32_t noutputs;
    VX_D3D11_SIGNATURE_PARAMETER_DESC *patch;
    uint32_t npatch;
};

static void *g_type_vtbl[11];
static void *g_var_vtbl[4];
static void *g_cb_vtbl[3];
static void *g_refl_vtbl[22];

// Sentinel invalid objects (D3DReflect returns valid pointers whose GetDesc returns E_FAIL).
static vx_refl_type g_invalid_type;
static vx_refl_var g_invalid_var;
static vx_refl_cb g_invalid_cb;

static void free_type_children(vx_refl_type *t) {
    if (!t || !t->members) return;
    for (uint32_t i = 0; i < t->desc.Members; i++) free_type_children(&t->members[i]);
    free(t->members);
    free(t->member_names);
    t->members = NULL;
    t->member_names = NULL;
}

static void parse_rdef_type(const uint8_t *rdef, size_t rdef_len, uint32_t off, int is_sm5, vx_refl_type *out, int depth) {
    memset(out, 0, sizeof *out);
    out->vtbl = g_type_vtbl;
    if (!off || off + 16 > rdef_len || depth > 16) return;
    out->desc.Class = rd16(rdef, rdef_len, off + 0);
    out->desc.Type = rd16(rdef, rdef_len, off + 2);
    out->desc.Rows = rd16(rdef, rdef_len, off + 4);
    out->desc.Columns = rd16(rdef, rdef_len, off + 6);
    out->desc.Elements = rd16(rdef, rdef_len, off + 8);
    uint32_t nmem = rd16(rdef, rdef_len, off + 10);
    uint32_t mem_off = rd32(rdef, rdef_len, off + 12);
    out->desc.Members = nmem;
    if (is_sm5 && off + 36 <= rdef_len) {
        uint32_t name_off = rd32(rdef, rdef_len, off + 32);
        if (name_off) out->desc.Name = rd_cstr(rdef, rdef_len, name_off);
    }
    if (!out->desc.Name || !out->desc.Name[0]) {
        static const char *const base_names[] = {
            "void", "bool", "int", "float", "string", "texture", "texture1d", "texture2d",
            "texture3d", "texturecube", "sampler", "sampler1d", "sampler2d", "sampler3d",
            "samplercube", "pixelshader", "vertexshader", "pixelfragment", "vertexfragment",
            "uint", "uint8", "geometryshader", "rasterizer", "depthstencil", "blend",
            "buffer", "cbuffer", "tbuffer", "texture1darray", "texture2darray",
            "rendertargetview", "depthstencilview", "texture2dms", "texture2dmsarray",
            "texturecubearray", "hullshader", "domainshader", "interface", "computeshader",
            "double", "rwtexture1d", "rwtexture1darray", "rwtexture2d", "rwtexture2darray",
            "rwtexture3d", "rwbuffer", "byteaddress_buffer", "rwbyteaddress_buffer",
            "structured_buffer", "rwstructured_buffer", "append_structured_buffer",
            "consume_structured_buffer", "min8float", "min10float", "min16float",
            "min12int", "min16int", "min16uint"
        };
        if (out->desc.Type < sizeof(base_names) / sizeof(base_names[0])) out->desc.Name = base_names[out->desc.Type];
        else out->desc.Name = "";
    }
    if (nmem && mem_off && mem_off + (size_t)nmem * 12 <= rdef_len) {
        out->members = calloc(nmem, sizeof(vx_refl_type));
        out->member_names = calloc(nmem, sizeof(const char *));
        if (out->members && out->member_names) {
            for (uint32_t i = 0; i < nmem; i++) {
                size_t mo = mem_off + (size_t)i * 12;
                uint32_t m_name = rd32(rdef, rdef_len, mo + 0);
                uint32_t m_type = rd32(rdef, rdef_len, mo + 4);
                uint32_t m_off = rd32(rdef, rdef_len, mo + 8);
                out->member_names[i] = rd_cstr(rdef, rdef_len, m_name);
                parse_rdef_type(rdef, rdef_len, m_type, is_sm5, &out->members[i], depth + 1);
                out->members[i].desc.Offset = m_off;
            }
        } else {
            free(out->members); free(out->member_names);
            out->members = NULL; out->member_names = NULL; out->desc.Members = 0;
        }
    }
}

static void parse_sig_chunk(const uint8_t *ch, size_t len, int has_stream, int has_minprec,
                            VX_D3D11_SIGNATURE_PARAMETER_DESC **out_arr, uint32_t *out_n) {
    if (len < 8) return;
    uint32_t n = rd32(ch, len, 0);
    size_t stride = has_minprec ? 32 : (has_stream ? 28 : 24);
    if (!n || 8 + (size_t)n * stride > len) return;
    VX_D3D11_SIGNATURE_PARAMETER_DESC *arr = calloc(n, sizeof *arr);
    if (!arr) return;
    for (uint32_t i = 0; i < n; i++) {
        size_t o = 8 + (size_t)i * stride;
        uint32_t stream = 0;
        if (has_stream || has_minprec) { stream = rd32(ch, len, o); o += 4; }
        uint32_t name_off = rd32(ch, len, o + 0);
        arr[i].SemanticName = rd_cstr(ch, len, name_off);
        arr[i].SemanticIndex = rd32(ch, len, o + 4);
        arr[i].SystemValueType = rd32(ch, len, o + 8);
        arr[i].ComponentType = rd32(ch, len, o + 12);
        arr[i].Register = rd32(ch, len, o + 16);
        arr[i].Mask = ch[o + 20];
        arr[i].ReadWriteMask = ch[o + 21];
        arr[i].Stream = stream;
        arr[i].MinPrecision = has_minprec ? rd32(ch, len, o + 24) : 0;
    }
    *out_arr = arr;
    *out_n = n;
}

static int parse_rdef_chunk(vx_refl *r, const uint8_t *ch, size_t len) {
    if (len < 28) return -1;
    uint32_t cb_count = rd32(ch, len, 0);
    uint32_t cb_off = rd32(ch, len, 4);
    uint32_t res_count = rd32(ch, len, 8);
    uint32_t res_off = rd32(ch, len, 12);
    uint32_t ver_raw = rd32(ch, len, 16); // low 16: minor/major, high 16: shader type
    uint32_t flags = rd32(ch, len, 20);
    uint32_t creator_off = rd32(ch, len, 24);
    // RDEF version word has legacy program type in high 16 (0xFFFF=PS, 0xFFFE=VS,
    // 'GS'=GS, 'HS'=HS, 'DS'=DS, 'CS'=CS), major in bits 8..15, minor in bits 0..7.
    // D3D11_SHADER_DESC.Version uses D3D11_SHADER_VERSION_TYPE (0=PS, 1=VS, 2=GS, 3=HS, 4=DS, 5=CS)
    // in high 16 and (major << 4) | minor in low 8.
    uint32_t major = (ver_raw >> 8) & 0xff;
    uint32_t minor = ver_raw & 0xff;
    uint32_t raw_type = (ver_raw >> 16) & 0xffff;
    uint32_t shver_type = 0;
    if (raw_type == 0xffffu) shver_type = 0;       // D3D11_SHVER_PIXEL_SHADER
    else if (raw_type == 0xfffeu) shver_type = 1;  // D3D11_SHVER_VERTEX_SHADER
    else if (raw_type == 0x4753u) shver_type = 2;  // 'GS' -> D3D11_SHVER_GEOMETRY_SHADER
    else if (raw_type == 0x4853u) shver_type = 3;  // 'HS' -> D3D11_SHVER_HULL_SHADER
    else if (raw_type == 0x4453u) shver_type = 4;  // 'DS' -> D3D11_SHVER_DOMAIN_SHADER
    else if (raw_type == 0x4353u) shver_type = 5;  // 'CS' -> D3D11_SHVER_COMPUTE_SHADER
    else shver_type = raw_type;
    int is_sm5 = (major >= 5) && (len >= 60) && (rd32(ch, len, 28) == 0x31314452u /* "RD11" */);
    r->desc.Version = (shver_type << 16) | ((major & 0xfu) << 4) | (minor & 0xfu);
    r->desc.Creator = rd_cstr(ch, len, creator_off);
    r->desc.Flags = flags;

    size_t cb_stride = 24;
    size_t res_stride = 32;
    size_t var_stride = is_sm5 ? 40 : 24;
    if (is_sm5) {
        uint32_t h_cb = rd32(ch, len, 36);
        uint32_t h_res = rd32(ch, len, 40);
        uint32_t h_var = rd32(ch, len, 44);
        if (h_cb >= 24) cb_stride = h_cb;
        if (h_res >= 32) res_stride = h_res;
        if (h_var >= 24) var_stride = h_var;
    }
    if (res_count && res_off && res_off + (size_t)res_count * res_stride <= len) {
        r->res = calloc(res_count, sizeof *r->res);
        if (r->res) {
            r->nres = res_count;
            for (uint32_t i = 0; i < res_count; i++) {
                size_t o = res_off + (size_t)i * res_stride;
                r->res[i].Name = rd_cstr(ch, len, rd32(ch, len, o + 0));
                r->res[i].Type = rd32(ch, len, o + 4);
                r->res[i].ReturnType = rd32(ch, len, o + 8);
                r->res[i].Dimension = rd32(ch, len, o + 12);
                r->res[i].NumSamples = rd32(ch, len, o + 16);
                r->res[i].BindPoint = rd32(ch, len, o + 20);
                r->res[i].BindCount = rd32(ch, len, o + 24);
                r->res[i].uFlags = rd32(ch, len, o + 28);
            }
        }
    }

    if (cb_count && cb_off && cb_off + (size_t)cb_count * cb_stride <= len) {
        r->cbs = calloc(cb_count, sizeof *r->cbs);
        if (r->cbs) {
            r->ncbs = cb_count;
            for (uint32_t i = 0; i < cb_count; i++) {
                size_t co = cb_off + (size_t)i * cb_stride;
                vx_refl_cb *cb = &r->cbs[i];
                cb->vtbl = g_cb_vtbl;
                cb->desc.Name = rd_cstr(ch, len, rd32(ch, len, co + 0));
                uint32_t nvars = rd32(ch, len, co + 4);
                uint32_t vars_off = rd32(ch, len, co + 8);
                cb->desc.Size = rd32(ch, len, co + 12);
                cb->desc.uFlags = rd32(ch, len, co + 16);
                cb->desc.Type = rd32(ch, len, co + 20);
                cb->desc.Variables = nvars;
                if (nvars && vars_off && vars_off + (size_t)nvars * var_stride <= len) {
                    cb->vars = calloc(nvars, sizeof *cb->vars);
                    if (cb->vars) {
                        cb->nvars = nvars;
                        for (uint32_t v = 0; v < nvars; v++) {
                            size_t vo = vars_off + (size_t)v * var_stride;
                            vx_refl_var *vr = &cb->vars[v];
                            vr->vtbl = g_var_vtbl;
                            vr->parent_cb = cb;
                            vr->desc.Name = rd_cstr(ch, len, rd32(ch, len, vo + 0));
                            vr->desc.StartOffset = rd32(ch, len, vo + 4);
                            vr->desc.Size = rd32(ch, len, vo + 8);
                            vr->desc.uFlags = rd32(ch, len, vo + 12);
                            uint32_t type_off = rd32(ch, len, vo + 16);
                            uint32_t def_off = rd32(ch, len, vo + 20);
                            if (def_off && def_off + vr->desc.Size <= len)
                                vr->desc.DefaultValue = (void *)(ch + def_off);
                            if (is_sm5) {
                                vr->desc.StartTexture = rd32(ch, len, vo + 24);
                                vr->desc.TextureSize = rd32(ch, len, vo + 28);
                                vr->desc.StartSampler = rd32(ch, len, vo + 32);
                                vr->desc.SamplerSize = rd32(ch, len, vo + 36);
                            } else {
                                vr->desc.StartTexture = ~0u;
                                vr->desc.StartSampler = ~0u;
                            }
                            parse_rdef_type(ch, len, type_off, is_sm5, &vr->type, 0);
                        }
                    }
                }
            }
        }
    }
    r->desc.ConstantBuffers = r->ncbs;
    r->desc.BoundResources = r->nres;
    return 0;
}

// ---- ID3D11ShaderReflectionType ----
static WINAPI LONG rtype_GetDesc(vx_refl_type *self, VX_D3D11_SHADER_TYPE_DESC *out) {
    if (!self || self == &g_invalid_type || !out) return E_FAIL;
    *out = self->desc;
    return S_OK;
}
static WINAPI vx_refl_type *rtype_GetMemberTypeByIndex(vx_refl_type *self, uint32_t idx) {
    if (!self || self == &g_invalid_type || idx >= self->desc.Members || !self->members) return &g_invalid_type;
    return &self->members[idx];
}
static WINAPI vx_refl_type *rtype_GetMemberTypeByName(vx_refl_type *self, const char *name) {
    if (!self || self == &g_invalid_type || !name || !self->members || !self->member_names) return &g_invalid_type;
    for (uint32_t i = 0; i < self->desc.Members; i++)
        if (self->member_names[i] && !strcmp(self->member_names[i], name)) return &self->members[i];
    return &g_invalid_type;
}
static WINAPI const char *rtype_GetMemberTypeName(vx_refl_type *self, uint32_t idx) {
    if (!self || self == &g_invalid_type || idx >= self->desc.Members || !self->member_names) return NULL;
    return self->member_names[idx];
}
static WINAPI LONG rtype_IsEqual(vx_refl_type *self, vx_refl_type *other) {
    if (!self || !other || self == &g_invalid_type || other == &g_invalid_type) return E_FAIL;
    return (self->desc.Class == other->desc.Class && self->desc.Type == other->desc.Type &&
            self->desc.Rows == other->desc.Rows && self->desc.Columns == other->desc.Columns &&
            self->desc.Elements == other->desc.Elements && self->desc.Members == other->desc.Members) ? S_OK : 1;
}
static WINAPI vx_refl_type *rtype_GetSubType(vx_refl_type *self) { (void)self; return &g_invalid_type; }
static WINAPI vx_refl_type *rtype_GetBaseClass(vx_refl_type *self) { (void)self; return &g_invalid_type; }
static WINAPI uint32_t rtype_GetNumInterfaces(vx_refl_type *self) { (void)self; return 0; }
static WINAPI vx_refl_type *rtype_GetInterfaceByIndex(vx_refl_type *self, uint32_t idx) { (void)self; (void)idx; return &g_invalid_type; }
static WINAPI LONG rtype_IsOfType(vx_refl_type *self, vx_refl_type *other) { return rtype_IsEqual(self, other); }
static WINAPI LONG rtype_ImplementsInterface(vx_refl_type *self, vx_refl_type *base) { (void)self; (void)base; return 1; }

// ---- ID3D11ShaderReflectionVariable ----
static WINAPI LONG rvar_GetDesc(vx_refl_var *self, VX_D3D11_SHADER_VARIABLE_DESC *out) {
    if (!self || self == &g_invalid_var || !out) return E_FAIL;
    *out = self->desc;
    return S_OK;
}
static WINAPI vx_refl_type *rvar_GetType(vx_refl_var *self) {
    if (!self || self == &g_invalid_var) return &g_invalid_type;
    return &self->type;
}
static WINAPI vx_refl_cb *rvar_GetBuffer(vx_refl_var *self) {
    if (!self || self == &g_invalid_var || !self->parent_cb) return &g_invalid_cb;
    return self->parent_cb;
}
static WINAPI uint32_t rvar_GetInterfaceSlot(vx_refl_var *self, uint32_t idx) { (void)self; (void)idx; return ~0u; }

// ---- ID3D11ShaderReflectionConstantBuffer ----
static WINAPI LONG rcb_GetDesc(vx_refl_cb *self, VX_D3D11_SHADER_BUFFER_DESC *out) {
    if (!self || self == &g_invalid_cb || !out) return E_FAIL;
    *out = self->desc;
    return S_OK;
}
static WINAPI vx_refl_var *rcb_GetVariableByIndex(vx_refl_cb *self, uint32_t idx) {
    if (!self || self == &g_invalid_cb || idx >= self->nvars || !self->vars) return &g_invalid_var;
    return &self->vars[idx];
}
static WINAPI vx_refl_var *rcb_GetVariableByName(vx_refl_cb *self, const char *name) {
    if (!self || self == &g_invalid_cb || !name || !self->vars) return &g_invalid_var;
    for (uint32_t i = 0; i < self->nvars; i++)
        if (self->vars[i].desc.Name && !strcmp(self->vars[i].desc.Name, name)) return &self->vars[i];
    return &g_invalid_var;
}

// ---- ID3D11ShaderReflection ----
static WINAPI LONG refl_QueryInterface(vx_refl *self, const void *riid, void **out) {
    (void)riid;
    if (!out) return E_INVALIDARG;
    *out = self;
    __sync_add_and_fetch(&self->ref, 1);
    return S_OK;
}
static WINAPI uint32_t refl_AddRef(vx_refl *self) { return (uint32_t)__sync_add_and_fetch(&self->ref, 1); }
static WINAPI uint32_t refl_Release(vx_refl *self) {
    int32_t n = __sync_sub_and_fetch(&self->ref, 1);
    if (n <= 0) {
        for (uint32_t i = 0; i < self->ncbs; i++) {
            for (uint32_t v = 0; v < self->cbs[i].nvars; v++) free_type_children(&self->cbs[i].vars[v].type);
            free(self->cbs[i].vars);
        }
        free(self->cbs);
        free(self->res);
        free(self->inputs);
        free(self->outputs);
        free(self->patch);
        free(self->blob);
        free(self);
        return 0;
    }
    return (uint32_t)n;
}
static WINAPI LONG refl_GetDesc(vx_refl *self, VX_D3D11_SHADER_DESC *out) {
    if (!self || !out) return E_INVALIDARG;
    *out = self->desc;
    return S_OK;
}
static WINAPI vx_refl_cb *refl_GetConstantBufferByIndex(vx_refl *self, uint32_t idx) {
    if (!self || idx >= self->ncbs) return &g_invalid_cb;
    return &self->cbs[idx];
}
static WINAPI vx_refl_cb *refl_GetConstantBufferByName(vx_refl *self, const char *name) {
    if (!self || !name) return &g_invalid_cb;
    for (uint32_t i = 0; i < self->ncbs; i++)
        if (self->cbs[i].desc.Name && !strcmp(self->cbs[i].desc.Name, name)) return &self->cbs[i];
    return &g_invalid_cb;
}
static WINAPI LONG refl_GetResourceBindingDesc(vx_refl *self, uint32_t idx, VX_D3D11_SHADER_INPUT_BIND_DESC *out) {
    if (!self || !out || idx >= self->nres) return E_INVALIDARG;
    *out = self->res[idx];
    return S_OK;
}
static WINAPI LONG refl_GetInputParameterDesc(vx_refl *self, uint32_t idx, VX_D3D11_SIGNATURE_PARAMETER_DESC *out) {
    if (!self || !out || idx >= self->ninputs) return E_INVALIDARG;
    *out = self->inputs[idx];
    return S_OK;
}
static WINAPI LONG refl_GetOutputParameterDesc(vx_refl *self, uint32_t idx, VX_D3D11_SIGNATURE_PARAMETER_DESC *out) {
    if (!self || !out || idx >= self->noutputs) return E_INVALIDARG;
    *out = self->outputs[idx];
    return S_OK;
}
static WINAPI LONG refl_GetPatchConstantParameterDesc(vx_refl *self, uint32_t idx, VX_D3D11_SIGNATURE_PARAMETER_DESC *out) {
    if (!self || !out || idx >= self->npatch) return E_INVALIDARG;
    *out = self->patch[idx];
    return S_OK;
}
static WINAPI vx_refl_var *refl_GetVariableByName(vx_refl *self, const char *name) {
    if (!self || !name) return &g_invalid_var;
    for (uint32_t i = 0; i < self->ncbs; i++) {
        vx_refl_var *v = rcb_GetVariableByName(&self->cbs[i], name);
        if (v != &g_invalid_var) return v;
    }
    return &g_invalid_var;
}
static WINAPI LONG refl_GetResourceBindingDescByName(vx_refl *self, const char *name, VX_D3D11_SHADER_INPUT_BIND_DESC *out) {
    if (!self || !name || !out) return E_INVALIDARG;
    for (uint32_t i = 0; i < self->nres; i++)
        if (self->res[i].Name && !strcmp(self->res[i].Name, name)) { *out = self->res[i]; return S_OK; }
    return E_INVALIDARG;
}
static WINAPI uint32_t refl_GetZero(vx_refl *self) { (void)self; return 0; }
static WINAPI LONG refl_GetMinFeatureLevel(vx_refl *self, uint32_t *lvl) { (void)self; if (lvl) *lvl = 0xb000; return S_OK; }
static WINAPI uint32_t refl_GetThreadGroupSize(vx_refl *self, uint32_t *x, uint32_t *y, uint32_t *z) {
    (void)self; if (x) *x = 1; if (y) *y = 1; if (z) *z = 1; return 1;
}
static WINAPI uint64_t refl_GetRequiresFlags(vx_refl *self) { (void)self; return 0; }

static WINAPI LONG D3DReflect(const void *src, size_t src_len, const void *riid, void **out) {
    (void)riid;
    if (!src || src_len < 32 || !out) return E_INVALIDARG;
    *out = NULL;
    const uint8_t *b = (const uint8_t *)src;
    if (memcmp(b, "DXBC", 4) != 0) return E_INVALIDARG;
    uint32_t nchunks = rd32(b, src_len, 28);
    if (32 + (size_t)nchunks * 4 > src_len) return E_INVALIDARG;

    vx_refl *r = calloc(1, sizeof *r);
    if (!r) return E_OUTOFMEMORY;
    r->vtbl = g_refl_vtbl;
    r->ref = 1;
    r->blob = malloc(src_len);
    if (!r->blob) { free(r); return E_OUTOFMEMORY; }
    memcpy(r->blob, src, src_len);
    r->blob_len = src_len;
    r->desc.Creator = "";

    for (uint32_t i = 0; i < nchunks; i++) {
        uint32_t off = rd32(r->blob, src_len, 32 + (size_t)i * 4);
        if (off + 8 > src_len) continue;
        const uint8_t *tag = r->blob + off;
        uint32_t clen = rd32(r->blob, src_len, off + 4);
        if (off + 8 + clen > src_len) continue;
        const uint8_t *ch = r->blob + off + 8;
        if (!memcmp(tag, "RDEF", 4)) parse_rdef_chunk(r, ch, clen);
        else if (!memcmp(tag, "ISGN", 4) && !r->inputs) parse_sig_chunk(ch, clen, 0, 0, &r->inputs, &r->ninputs);
        else if (!memcmp(tag, "ISG1", 4)) { free(r->inputs); r->inputs = NULL; r->ninputs = 0; parse_sig_chunk(ch, clen, 1, 1, &r->inputs, &r->ninputs); }
        else if (!memcmp(tag, "OSGN", 4) && !r->outputs) parse_sig_chunk(ch, clen, 0, 0, &r->outputs, &r->noutputs);
        else if (!memcmp(tag, "OSG5", 4) && !r->outputs) parse_sig_chunk(ch, clen, 1, 0, &r->outputs, &r->noutputs);
        else if (!memcmp(tag, "OSG1", 4)) { free(r->outputs); r->outputs = NULL; r->noutputs = 0; parse_sig_chunk(ch, clen, 1, 1, &r->outputs, &r->noutputs); }
        else if (!memcmp(tag, "PCSG", 4) && !r->patch) parse_sig_chunk(ch, clen, 0, 0, &r->patch, &r->npatch);
        else if (!memcmp(tag, "PSG1", 4)) { free(r->patch); r->patch = NULL; r->npatch = 0; parse_sig_chunk(ch, clen, 1, 1, &r->patch, &r->npatch); }
    }
    r->desc.InputParameters = r->ninputs;
    r->desc.OutputParameters = r->noutputs;
    r->desc.PatchConstantParameters = r->npatch;
    *out = r;
    return S_OK;
}

static const vx_export d3dcompiler_exports[] = {
    VX_EXPORT(D3DReflect),
};

void vx_d3dcompiler_init(void) {
    g_type_vtbl[0] = rtype_GetDesc;
    g_type_vtbl[1] = rtype_GetMemberTypeByIndex;
    g_type_vtbl[2] = rtype_GetMemberTypeByName;
    g_type_vtbl[3] = rtype_GetMemberTypeName;
    g_type_vtbl[4] = rtype_IsEqual;
    g_type_vtbl[5] = rtype_GetSubType;
    g_type_vtbl[6] = rtype_GetBaseClass;
    g_type_vtbl[7] = rtype_GetNumInterfaces;
    g_type_vtbl[8] = rtype_GetInterfaceByIndex;
    g_type_vtbl[9] = rtype_IsOfType;
    g_type_vtbl[10] = rtype_ImplementsInterface;

    g_var_vtbl[0] = rvar_GetDesc;
    g_var_vtbl[1] = rvar_GetType;
    g_var_vtbl[2] = rvar_GetBuffer;
    g_var_vtbl[3] = rvar_GetInterfaceSlot;

    g_cb_vtbl[0] = rcb_GetDesc;
    g_cb_vtbl[1] = rcb_GetVariableByIndex;
    g_cb_vtbl[2] = rcb_GetVariableByName;

    g_refl_vtbl[0] = refl_QueryInterface;
    g_refl_vtbl[1] = refl_AddRef;
    g_refl_vtbl[2] = refl_Release;
    g_refl_vtbl[3] = refl_GetDesc;
    g_refl_vtbl[4] = refl_GetConstantBufferByIndex;
    g_refl_vtbl[5] = refl_GetConstantBufferByName;
    g_refl_vtbl[6] = refl_GetResourceBindingDesc;
    g_refl_vtbl[7] = refl_GetInputParameterDesc;
    g_refl_vtbl[8] = refl_GetOutputParameterDesc;
    g_refl_vtbl[9] = refl_GetPatchConstantParameterDesc;
    g_refl_vtbl[10] = refl_GetVariableByName;
    g_refl_vtbl[11] = refl_GetResourceBindingDescByName;
    g_refl_vtbl[12] = refl_GetZero; // GetMovInstructionCount
    g_refl_vtbl[13] = refl_GetZero; // GetMovcInstructionCount
    g_refl_vtbl[14] = refl_GetZero; // GetConversionInstructionCount
    g_refl_vtbl[15] = refl_GetZero; // GetBitwiseInstructionCount
    g_refl_vtbl[16] = refl_GetZero; // GetGSInputPrimitive
    g_refl_vtbl[17] = refl_GetZero; // IsSampleFrequencyShader
    g_refl_vtbl[18] = refl_GetZero; // GetNumInterfaceSlots
    g_refl_vtbl[19] = refl_GetMinFeatureLevel;
    g_refl_vtbl[20] = refl_GetThreadGroupSize;
    g_refl_vtbl[21] = refl_GetRequiresFlags;

    g_invalid_type.vtbl = g_type_vtbl;
    g_invalid_var.vtbl = g_var_vtbl;
    g_invalid_cb.vtbl = g_cb_vtbl;

    vx_register_module("d3dcompiler_47.dll", d3dcompiler_exports, sizeof d3dcompiler_exports / sizeof d3dcompiler_exports[0]);
    vx_register_module("d3dcompiler_46.dll", d3dcompiler_exports, sizeof d3dcompiler_exports / sizeof d3dcompiler_exports[0]);
    vx_register_module("d3dcompiler_43.dll", d3dcompiler_exports, sizeof d3dcompiler_exports / sizeof d3dcompiler_exports[0]);
}

#ifdef __aarch64__
#include "thunks/d3dcompiler.c.inc"
#endif
