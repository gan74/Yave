
#ifndef STRUCT_SLANG
#define STRUCT_SLANG


#ifdef __cplusplus
#define SLANG_PTR(type) u64
#define SLANG_CTOR(Type) Type
#define SLANG_CONST const
#else
// Intel's driver returns null pipelines for pointers to structs in SPIR-V: always go through uint* and load_bda
#define SLANG_PTR(type) uint*
#define SLANG_CTOR(Type) __init
#define SLANG_CONST
#endif

static const uint max_light_per_tile = 30;
static const uint light_cluster_tile_size = 16;

enum /*class*/ TextureSlots : uint {
    Albedo                      = 0,
    Normal                      = 1,
    Emissive                    = 2,
    MetallicRoughnessSpecular   = 3,
    SpecularColor               = 4,
};

enum class MaterialFlags : uint {
    None                        = 0x00,
    AlphaTested                 = 0x01,
};

enum class TAAFeatureBits : uint {
    ClampingBit                 = 0x01,
    DenoiseBit                  = 0x02,
    LumWeightBit                = 0x04,
};

enum class TAAMask : uint {
    None                        = 0,
    UvOutOfBounds               = 1,
    MotionMismatch              = 2,
    DepthOutOfBounds            = 3,
    Deoccluded                  = 4,
};


struct TransformableData {
    float4x4 current;
    float4x4 last;
};

struct CameraMatrices {
    float4x4 view_proj;
    float4x4 inv_view_proj;
};

struct Camera {
    CameraMatrices curr;
    CameraMatrices prev;

    float2 jitter;
    float2 prev_jitter;

    float2 combined_jitter;
    float2 padding_0;

    float4x4 proj;
    float4x4 inv_proj;

    float4x4 view;
    float4x4 inv_view;

    float3 position;
    float aspect;

    float3 prev_position;
    uint padding_1;

    float3 forward;
    uint padding_2;

    float3 up;
    uint padding_3;
};

struct MaterialData {
    float3 emissive_factor;
    float roughness_factor;

    float3 base_color_factor;
    float metallic_factor;

    float3 specular_color_factor;
    float specular_factor;

    uint texture_indices[7];
    MaterialFlags flags;

    float alpha_factor;
    float alpha_cutoff;
    uint padding_0;
    uint padding_1;

    bool is(MaterialFlags f) SLANG_CONST {
        return (uint(flags) & uint(f)) == uint(f);
    }
};

struct ExposureParams {
    float exposure;
    float avg_lum;
    float max_lum;

    uint padding_0;
};

struct DirectionalLight {
    float3 direction;
    float cos_disk;

    float3 color;
    uint cast_shadow;

    uint4 shadow_map_indices;
};

struct PointLight {
    float3 position;
    float range;

    float3 color;
    float falloff;

    float min_radius;
    uint shadow_map_index;
    uint padding_0;
    uint padding_1;
};

struct SpotLight {
    float3 position;
    float range;

    float3 color;
    float falloff;

    float3 forward;
    float min_radius;

    float2 att_scale_offset;
    float sin_angle;
    uint shadow_map_index;

    float3 encl_sphere_center;
    float encl_sphere_radius;
};

struct ShadowMapInfo {
    float4x4 view_proj;

    float2 uv_offset;
    float2 uv_mul;

    float size;
    float texel_size;
    uint padding_0;
    uint padding_1;
};

struct PickingData {
    float depth;
    uint entity_index;
};


struct MeshObject {
    uint transform_index;
    uint material_index;
    uint mesh_data_index;
};

struct LightTile {
    uint16_t point_count;
    uint16_t spot_count;
    uint16_t indices[max_light_per_tile];
};

struct LightClusterInfo {
    uint directional_count;
    uint point_count;
    uint spot_count;
    uint grid_size_x;

    SLANG_PTR(DirectionalLight) directional_lights;
    SLANG_PTR(PointLight) point_lights;
    SLANG_PTR(SpotLight) spot_lights;
};

struct UnalignedFloat3 {
    float x, y, z;

    float3 to_float3() SLANG_CONST {
        return float3(x, y, z);
    }
};

struct StaticMeshData {
    SLANG_PTR(UnalignedFloat3) positions;
    SLANG_PTR(uint2) tbns;
    SLANG_PTR(float2) uvs;
    SLANG_PTR(uint) padding_0;
};

struct AtmosphereParams {
    float3 solar_irradiance;
    float sun_angular_radius;

    float bottom_radius;
    float top_radius;
    float2 padding_0;

    SLANG_CTOR(AtmosphereParams)() {
        // Bruneton Earth defaults (demo.cc); wavelengths 680/550/440 nm.
        solar_irradiance = float3(1.5);
        sun_angular_radius = 0.00935 / 2.0;
        bottom_radius = 6360000.0;
        top_radius = 6420000.0;
        padding_0 = float2(0.0);
    }
};

struct RTGICell {
    float3 radiance;
    float weight;

    float fast_lum;
    float frame_lum;
    float frame_lum_sq;
    uint packed_frame_counts;

};

#endif
