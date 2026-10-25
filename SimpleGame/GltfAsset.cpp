#include "stdafx.h"
#include "GltfAsset.h"
#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
#include "Dependencies/cgltf/cgltf.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace
{
using Matrix = std::array<float, 16>;
constexpr size_t MaxTriangles = 50000;
constexpr size_t MaxNodes = 4096;

Matrix Identity()
{
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Matrix Multiply(const Matrix& a, const Matrix& b)
{
    Matrix result = {};
    for (int c = 0; c < 4; ++c)
    {
        for (int r = 0; r < 4; ++r)
        {
            for (int k = 0; k < 4; ++k)
            {
                result[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
            }
        }
    }
    return result;
}

AssetVector Transform(const Matrix& m, const AssetVector& p)
{
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
}

void Require(bool valid, const char* message)
{
    if (!valid)
    {
        throw std::runtime_error(message);
    }
}

std::vector<float> Unpack(const cgltf_accessor* accessor, cgltf_type type)
{
    Require(accessor && accessor->type == type && accessor->count <= 1000000, "Invalid accessor type/count");
    std::vector<float> values(accessor->count * cgltf_num_components(type));
    Require(cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) == values.size(),
            "Cannot decode accessor (including sparse/normalized data)");
    for (float value : values)
    {
        Require(std::isfinite(value), "Non-finite accessor value");
    }
    return values;
}

const cgltf_accessor* Attribute(const cgltf_primitive& p, cgltf_attribute_type type, int set = 0)
{
    for (size_t i = 0; i < p.attributes_count; ++i)
    {
        if (p.attributes[i].type == type && p.attributes[i].index == set)
        {
            return p.attributes[i].data;
        }
    }
    return nullptr;
}

struct Node
{
    std::string name;
    int parent = -1;
    bool visible = false, matrixAuthored = false;
    std::array<float, 3> translation = {}, scale = {1, 1, 1};
    std::array<float, 4> rotation = {0, 0, 0, 1};
    Matrix matrix = Identity();
};

void Normalize(std::array<float, 4>& q)
{
    float length = 0;
    for (float v : q)
    {
        length += v * v;
    }
    if (length < 1.e-12f)
    {
        q = {0, 0, 0, 1};
        return;
    }
    length = std::sqrt(length);
    for (float& v : q)
    {
        v /= length;
    }
}

Matrix Local(const Node& n)
{
    if (n.matrixAuthored)
    {
        return n.matrix;
    }
    auto q = n.rotation;
    Normalize(q);
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {(1 - 2 * (y * y + z * z)) * n.scale[0],
            (2 * (x * y + z * w)) * n.scale[0],
            (2 * (x * z - y * w)) * n.scale[0],
            0,
            (2 * (x * y - z * w)) * n.scale[1],
            (1 - 2 * (x * x + z * z)) * n.scale[1],
            (2 * (y * z + x * w)) * n.scale[1],
            0,
            (2 * (x * z + y * w)) * n.scale[2],
            (2 * (y * z - x * w)) * n.scale[2],
            (1 - 2 * (x * x + y * y)) * n.scale[2],
            0,
            n.translation[0],
            n.translation[1],
            n.translation[2],
            1};
}

struct Skin
{
    std::vector<size_t> joints;
    std::vector<Matrix> inverseBind;
};

struct Vertex
{
    AssetVector position;
    std::array<unsigned int, 8> joints = {};
    std::array<float, 8> weights = {};
};

struct Primitive
{
    size_t material = 0;
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    bool weighted = false;
};

struct MeshInstance
{
    size_t mesh, node;
    int skin = -1;
};

struct Channel
{
    size_t node;
    cgltf_animation_path_type path;
    cgltf_interpolation_type interpolation;
    std::vector<float> times, values;
};

std::array<float, 4> Sample(const Channel& channel, float time)
{
    const size_t components = channel.path == cgltf_animation_path_type_rotation ? 4 : 3;
    const bool cubic = channel.interpolation == cgltf_interpolation_type_cubic_spline;
    const size_t stride = components * (cubic ? 3 : 1);
    const auto upper = std::upper_bound(channel.times.begin(), channel.times.end(), time);
    size_t a = upper == channel.times.begin() ? 0 : static_cast<size_t>(upper - channel.times.begin() - 1);
    size_t b = (std::min)(a + 1, channel.times.size() - 1);
    const float dt = channel.times[b] - channel.times[a];
    const float t = dt > 0 ? (std::clamp)((time - channel.times[a]) / dt, 0.f, 1.f) : 0.f;
    std::array<float, 4> result = {}, qa = {}, qb = {};
    for (size_t c = 0; c < components; ++c)
    {
        qa[c] = channel.values[a * stride + (cubic ? components : 0) + c];
        qb[c] = channel.values[b * stride + (cubic ? components : 0) + c];
    }
    if (channel.interpolation == cgltf_interpolation_type_step || a == b)
    {
        result = qa;
    }
    else if (cubic)
    {
        // glTF cubic tangents are derivatives; multiply them by the key interval.
        const float t2 = t * t, t3 = t2 * t;
        for (size_t c = 0; c < components; ++c)
        {
            result[c] = (2 * t3 - 3 * t2 + 1) * qa[c] +
                        (t3 - 2 * t2 + t) * dt * channel.values[a * stride + 2 * components + c] +
                        (-2 * t3 + 3 * t2) * qb[c] + (t3 - t2) * dt * channel.values[b * stride + c];
        }
    }
    else if (components == 4)
    {
        Normalize(qa);
        Normalize(qb);
        float dot = std::inner_product(qa.begin(), qa.end(), qb.begin(), 0.f);
        if (dot < 0)
        {
            dot = -dot;
            for (float& v : qb)
            {
                v = -v;
            }
        }
        float wa = 1 - t, wb = t;
        if (dot < .9995f)
        {
            const float angle = std::acos((std::clamp)(dot, 0.f, 1.f));
            wa = std::sin((1 - t) * angle) / std::sin(angle);
            wb = std::sin(t * angle) / std::sin(angle);
        }
        for (size_t c = 0; c < 4; ++c)
        {
            result[c] = wa * qa[c] + wb * qb[c];
        }
    }
    else
    {
        for (size_t c = 0; c < components; ++c)
        {
            result[c] = qa[c] + (qb[c] - qa[c]) * t;
        }
    }
    if (components == 4)
    {
        Normalize(result);
    }
    return result;
}
}

struct GltfAsset::Data
{
    std::string signature;
    std::vector<Node> nodes;
    std::map<std::string, size_t> namedNodes;
    std::vector<size_t> order;
    std::vector<Skin> skins;
    std::vector<std::vector<Primitive>> meshes;
    std::vector<MeshInstance> instances;
    std::vector<AssetMaterial> materials;
    std::vector<AssetClip> clips;
    std::vector<std::vector<Channel>> channels;
    size_t triangles = 0;
    AssetVector size;
};

GltfAsset::GltfAsset() : m_Data(std::make_unique<Data>())
{
}

GltfAsset::~GltfAsset() = default;

std::shared_ptr<const GltfAsset> GltfAsset::Load(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    Require(static_cast<bool>(stream), "Cannot open GLB");
    const auto length = stream.tellg();
    Require(length >= 20 && length <= 128 * 1024 * 1024, "GLB size must be 20 bytes .. 128 MiB");
    std::vector<char> bytes(static_cast<size_t>(length));
    stream.seekg(0);
    Require(static_cast<bool>(stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))),
            "Incomplete GLB read");
    cgltf_options options = {};
    options.type = cgltf_file_type_glb;
    cgltf_data* parsed = nullptr;
    const auto result = cgltf_parse(&options, bytes.data(), bytes.size(), &parsed);
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> document(parsed, cgltf_free);
    Require(result == cgltf_result_success, "Invalid glTF 2.0 GLB");
    auto& d = *document;
    Require(d.nodes_count <= MaxNodes && d.skins_count <= 256 && d.animations_count <= 128,
            "GLB scene exceeds runtime limits");
    // Runtime packages are self-contained: never follow network or arbitrary local buffer URIs.
    Require(d.buffers_count == 1 && !d.buffers[0].uri && d.bin, "Export embedded GLB buffers");
    for (size_t i = 0; i < d.extensions_required_count; ++i)
    {
        const std::string extension = d.extensions_required[i];
        Require(extension == "KHR_materials_emissive_strength" || extension == "KHR_materials_unlit" ||
                    extension == "KHR_mesh_quantization",
                "Unsupported required glTF extension");
    }
    for (size_t i = 0; i < d.buffer_views_count; ++i)
    {
        Require(!d.buffer_views[i].has_meshopt_compression, "meshopt-compressed buffers are unsupported");
    }
    Require(cgltf_load_buffers(&options, &d, nullptr) == cgltf_result_success, "Cannot load GLB BIN");
    Require(cgltf_validate(&d) == cgltf_result_success, "glTF accessor/scene validation failed");
    auto asset = std::shared_ptr<GltfAsset>(new GltfAsset());
    auto& out = *asset->m_Data;
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : bytes)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    std::ostringstream signature;
    signature << std::hex << hash;
    out.signature = signature.str();

    out.nodes.resize(d.nodes_count);
    std::vector<unsigned char> state(d.nodes_count, 0);
    for (size_t i = 0; i < d.nodes_count; ++i)
    {
        const auto& source = d.nodes[i];
        auto& node = out.nodes[i];
        node.name = source.name ? source.name : "";
        if (!node.name.empty())
        {
            Require(out.namedNodes.emplace(node.name, i).second,
                    "Node names must be unique for animation binding");
        }
        node.parent = source.parent ? static_cast<int>(source.parent - d.nodes) : -1;
        node.matrixAuthored = source.has_matrix != 0;
        std::copy_n(source.translation, 3, node.translation.begin());
        std::copy_n(source.rotation, 4, node.rotation.begin());
        std::copy_n(source.scale, 3, node.scale.begin());
        if (source.has_matrix)
        {
            std::copy_n(source.matrix, 16, node.matrix.begin());
        }
        for (float value : Local(node))
        {
            Require(std::isfinite(value), "Non-finite node transform");
        }
        Require(!source.has_mesh_gpu_instancing, "EXT_mesh_gpu_instancing is not supported");
    }
    // Iterative ancestor walk also rejects cycles without recursive stack growth.
    for (size_t i = 0; i < out.nodes.size(); ++i)
    {
        std::vector<size_t> chain;
        int n = static_cast<int>(i);
        while (n >= 0 && state[n] != 2)
        {
            Require(state[n] != 1, "Cycle in node hierarchy");
            state[n] = 1;
            chain.push_back(static_cast<size_t>(n));
            n = out.nodes[n].parent;
        }
        for (auto it = chain.rbegin(); it != chain.rend(); ++it)
        {
            state[*it] = 2;
            out.order.push_back(*it);
        }
    }
    const auto* scene = d.scene ? d.scene : (d.scenes_count ? &d.scenes[0] : nullptr);
    for (size_t i : out.order)
    {
        auto& node = out.nodes[i];
        node.visible = node.parent >= 0 && out.nodes[node.parent].visible;
        if (!scene)
        {
            node.visible = true;
        }
        else
        {
            for (size_t root = 0; root < scene->nodes_count; ++root)
            {
                node.visible = node.visible || scene->nodes[root] == &d.nodes[i];
            }
        }
    }

    for (size_t i = 0; i < d.materials_count; ++i)
    {
        const auto& m = d.materials[i];
        const auto& p = m.pbr_metallic_roughness;
        Require(!p.base_color_texture.texture && !m.emissive_texture.texture &&
                    !p.metallic_roughness_texture.texture && !m.normal_texture.texture &&
                    !m.occlusion_texture.texture,
                "Textured materials require a texture renderer");
        Require(m.alpha_mode == cgltf_alpha_mode_opaque, "Only opaque GLB materials are supported");
        AssetMaterial material;
        material.name = m.name ? m.name : "";
        std::copy_n(p.base_color_factor, 4, material.base.begin());
        const float strength = m.has_emissive_strength ? m.emissive_strength.emissive_strength : 1.f;
        for (size_t c = 0; c < 3; ++c)
        {
            material.emission[c] = m.emissive_factor[c] * strength;
            Require(std::isfinite(material.base[c]) && std::isfinite(material.emission[c]),
                    "Invalid material color");
        }
        material.metallic = p.metallic_factor;
        material.roughness = p.roughness_factor;
        material.unlit = m.unlit != 0;
        out.materials.push_back(material);
    }
    out.materials.push_back(AssetMaterial{});

    for (size_t s = 0; s < d.skins_count; ++s)
    {
        const auto& source = d.skins[s];
        Require(source.joints_count > 0 && source.joints_count <= 512, "Skin joint limit is 512");
        Skin skin;
        const auto matrices = source.inverse_bind_matrices
                                  ? Unpack(source.inverse_bind_matrices, cgltf_type_mat4)
                                  : std::vector<float>();
        Require(matrices.empty() || matrices.size() == source.joints_count * 16,
                "Inverse bind matrix count does not match joints");
        for (size_t j = 0; j < source.joints_count; ++j)
        {
            skin.joints.push_back(static_cast<size_t>(source.joints[j] - d.nodes));
            Matrix matrix = Identity();
            if (!matrices.empty())
            {
                std::copy_n(matrices.data() + j * 16, 16, matrix.begin());
            }
            skin.inverseBind.push_back(matrix);
        }
        out.skins.push_back(std::move(skin));
    }

    out.meshes.resize(d.meshes_count);
    for (size_t m = 0; m < d.meshes_count; ++m)
    {
        for (size_t p = 0; p < d.meshes[m].primitives_count; ++p)
        {
            const auto& source = d.meshes[m].primitives[p];
            Require(source.type == cgltf_primitive_type_triangles && !source.targets_count &&
                        !source.has_draco_mesh_compression,
                    "Use uncompressed triangles without morph targets");
            Primitive primitive;
            primitive.material = source.material ? static_cast<size_t>(source.material - d.materials)
                                                 : out.materials.size() - 1;
            Require(!Attribute(source, cgltf_attribute_type_color), "Bake vertex colors into materials");
            for (size_t attribute = 0; attribute < source.attributes_count; ++attribute)
            {
                const auto& item = source.attributes[attribute];
                Require(
                    (item.type != cgltf_attribute_type_joints && item.type != cgltf_attribute_type_weights) ||
                        item.index < 2,
                    "At most two joint/weight sets are supported");
            }
            const auto positions = Unpack(Attribute(source, cgltf_attribute_type_position), cgltf_type_vec3);
            primitive.vertices.resize(positions.size() / 3);
            for (size_t v = 0; v < primitive.vertices.size(); ++v)
            {
                primitive.vertices[v].position = {
                    positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]};
            }
            for (int set = 0; set < 2; ++set)
            {
                const auto* jointAccessor = Attribute(source, cgltf_attribute_type_joints, set);
                const auto* weightAccessor = Attribute(source, cgltf_attribute_type_weights, set);
                Require((jointAccessor == nullptr) == (weightAccessor == nullptr),
                        "Incomplete skin attributes");
                if (!jointAccessor)
                {
                    continue;
                }
                Require(set == 0 || primitive.weighted, "JOINTS_1 requires JOINTS_0");
                const auto joints = Unpack(jointAccessor, cgltf_type_vec4);
                const auto weights = Unpack(weightAccessor, cgltf_type_vec4);
                Require(joints.size() == primitive.vertices.size() * 4 && weights.size() == joints.size(),
                        "Skin attribute count mismatch");
                primitive.weighted = true;
                for (size_t v = 0; v < primitive.vertices.size(); ++v)
                {
                    for (size_t c = 0; c < 4; ++c)
                    {
                        const float joint = joints[v * 4 + c], weight = weights[v * 4 + c];
                        Require(joint >= 0 && joint < 512 && joint == std::floor(joint) && weight >= 0,
                                "Invalid joint or weight");
                        primitive.vertices[v].joints[set * 4 + c] = static_cast<unsigned int>(joint);
                        primitive.vertices[v].weights[set * 4 + c] = weight;
                    }
                }
            }
            const size_t count = source.indices ? source.indices->count : primitive.vertices.size();
            Require(count > 0 && count % 3 == 0 && count / 3 <= MaxTriangles, "Invalid triangle count");
            if (source.indices)
            {
                Require(source.indices->type == cgltf_type_scalar && !source.indices->is_sparse,
                        "Sparse index accessors are unsupported");
            }
            primitive.indices.reserve(count);
            for (size_t index = 0; index < count; ++index)
            {
                const size_t v = source.indices ? cgltf_accessor_read_index(source.indices, index) : index;
                Require(v < primitive.vertices.size(), "Triangle index out of range");
                primitive.indices.push_back(static_cast<unsigned int>(v));
            }
            out.meshes[m].push_back(std::move(primitive));
        }
    }
    for (size_t n = 0; n < d.nodes_count; ++n)
    {
        const auto& node = d.nodes[n];
        if (!node.mesh || !out.nodes[n].visible)
        {
            continue;
        }
        MeshInstance instance{static_cast<size_t>(node.mesh - d.meshes),
                              n,
                              node.skin ? static_cast<int>(node.skin - d.skins) : -1};
        for (const auto& primitive : out.meshes[instance.mesh])
        {
            out.triangles += primitive.indices.size() / 3;
            Require(out.triangles <= MaxTriangles, "Scene exceeds 50000 triangles");
            if (instance.skin >= 0)
            {
                Require(primitive.weighted, "Skinned mesh has no JOINTS_0/WEIGHTS_0");
                for (const auto& vertex : primitive.vertices)
                {
                    float sum = 0;
                    for (size_t c = 0; c < 8; ++c)
                    {
                        Require(vertex.joints[c] < out.skins[instance.skin].joints.size(),
                                "Joint index exceeds this skin");
                        sum += vertex.weights[c];
                    }
                    Require(std::isfinite(sum) && sum > 1.e-6f, "Skin weights must have a positive sum");
                }
            }
        }
        out.instances.push_back(instance);
    }

    for (size_t a = 0; a < d.animations_count; ++a)
    {
        const auto& source = d.animations[a];
        AssetClip clip{source.name ? source.name : "clip_" + std::to_string(a), 0};
        Require(std::none_of(out.clips.begin(),
                             out.clips.end(),
                             [&](const AssetClip& item)
                             {
                                 return item.name == clip.name;
                             }),
                "Animation clip names must be unique");
        std::vector<Channel> channels;
        for (size_t c = 0; c < source.channels_count; ++c)
        {
            const auto& src = source.channels[c];
            Require(src.target_node && src.sampler && src.target_path != cgltf_animation_path_type_weights,
                    "Only node TRS animation is supported");
            Channel channel;
            channel.node = static_cast<size_t>(src.target_node - d.nodes);
            channel.path = src.target_path;
            channel.interpolation = src.sampler->interpolation;
            Require(!out.nodes[channel.node].matrixAuthored, "Animated nodes must use TRS");
            Require(channel.path == cgltf_animation_path_type_translation ||
                        channel.path == cgltf_animation_path_type_rotation ||
                        channel.path == cgltf_animation_path_type_scale,
                    "Unsupported animation channel");
            channel.times = Unpack(src.sampler->input, cgltf_type_scalar);
            channel.values = Unpack(src.sampler->output,
                                    channel.path == cgltf_animation_path_type_rotation ? cgltf_type_vec4
                                                                                       : cgltf_type_vec3);
            Require(!channel.times.empty() && channel.times.front() >= 0, "Empty/negative animation keys");
            for (size_t k = 1; k < channel.times.size(); ++k)
            {
                Require(channel.times[k] > channel.times[k - 1], "Animation key times must increase");
            }
            const size_t components = channel.path == cgltf_animation_path_type_rotation ? 4 : 3;
            const size_t multiplier = channel.interpolation == cgltf_interpolation_type_cubic_spline ? 3 : 1;
            Require(channel.values.size() == channel.times.size() * components * multiplier,
                    "Animation sampler size mismatch");
            clip.duration = (std::max)(clip.duration, channel.times.back());
            channels.push_back(std::move(channel));
        }
        out.clips.push_back(std::move(clip));
        out.channels.push_back(std::move(channels));
    }
    Require(out.triangles > 0 || !out.clips.empty(), "No visible mesh or animation in the default scene");
    std::vector<AssetTriangle> bindPose;
    asset->Pose("", 0, false, bindPose);
    AssetVector low{(std::numeric_limits<float>::max)(),
                    (std::numeric_limits<float>::max)(),
                    (std::numeric_limits<float>::max)()};
    AssetVector high{-low.x, -low.y, -low.z};
    for (const auto& triangle : bindPose)
    {
        for (const auto& p : triangle.points)
        {
            low = {(std::min)(low.x, p.x), (std::min)(low.y, p.y), (std::min)(low.z, p.z)};
            high = {(std::max)(high.x, p.x), (std::max)(high.y, p.y), (std::max)(high.z, p.z)};
        }
    }
    if (!bindPose.empty())
    {
        out.size = {high.x - low.x, high.y - low.y, high.z - low.z};
    }
    return asset;
}

const std::vector<AssetMaterial>& GltfAsset::Materials() const
{
    return m_Data->materials;
}

const std::vector<AssetClip>& GltfAsset::Clips() const
{
    return m_Data->clips;
}

const std::string& GltfAsset::Signature() const
{
    return m_Data->signature;
}

bool GltfAsset::Skinned() const
{
    return std::any_of(m_Data->instances.begin(),
                       m_Data->instances.end(),
                       [](const MeshInstance& instance)
                       {
                           return instance.skin >= 0;
                       });
}

size_t GltfAsset::TriangleCount() const
{
    return m_Data->triangles;
}

AssetVector GltfAsset::Size() const
{
    return m_Data->size;
}

bool GltfAsset::CanAnimateFrom(const GltfAsset& source) const
{
    std::vector<bool> checked(source.m_Data->nodes.size(), false);
    for (const auto& clip : source.m_Data->channels)
    {
        for (const auto& channel : clip)
        {
            if (checked[channel.node])
            {
                continue;
            }
            checked[channel.node] = true;
            const auto& donor = source.m_Data->nodes[channel.node];
            const auto found = m_Data->namedNodes.find(donor.name);
            if (donor.name.empty() || found == m_Data->namedNodes.end())
            {
                return false;
            }
            const auto& target = m_Data->nodes[found->second];
            if (target.matrixAuthored)
            {
                return false;
            }
            const auto donorLocal = Local(donor), targetLocal = Local(target);
            for (size_t i = 0; i < 16; ++i)
            {
                if (std::abs(donorLocal[i] - targetLocal[i]) > .0001f)
                {
                    return false;
                }
            }
            const std::string parent = target.parent >= 0 ? m_Data->nodes[target.parent].name : "";
            const std::string donorParent = donor.parent >= 0 ? source.m_Data->nodes[donor.parent].name : "";
            if (parent != donorParent)
            {
                return false;
            }
        }
    }
    return !source.Clips().empty();
}

void GltfAsset::Pose(const std::string& clip,
                     double seconds,
                     bool loop,
                     std::vector<AssetTriangle>& triangles,
                     const GltfAsset* animationSource) const
{
    const auto& data = *m_Data;
    const auto& animation = animationSource ? *animationSource->m_Data : data;
    auto nodes = data.nodes;
    for (size_t c = 0; c < animation.clips.size(); ++c)
    {
        if (clip.empty() || animation.clips[c].name != clip)
        {
            continue;
        }
        const double duration = animation.clips[c].duration;
        const double safeTime = std::isfinite(seconds) ? (std::max)(0.0, seconds) : 0.0;
        const float time = static_cast<float>(loop && duration > 0 ? std::fmod(safeTime, duration)
                                                                   : (std::min)(safeTime, duration));
        for (const auto& channel : animation.channels[c])
        {
            const auto found = data.namedNodes.find(animation.nodes[channel.node].name);
            if (animationSource && found == data.namedNodes.end())
            {
                continue;
            }
            auto& node = nodes[animationSource ? found->second : channel.node];
            const auto sample = Sample(channel, time);
            if (channel.path == cgltf_animation_path_type_rotation)
            {
                node.rotation = sample;
            }
            else if (channel.path == cgltf_animation_path_type_translation)
            {
                std::copy_n(sample.begin(), 3, node.translation.begin());
            }
            else
            {
                std::copy_n(sample.begin(), 3, node.scale.begin());
            }
        }
        break;
    }
    std::vector<Matrix> world(nodes.size());
    for (size_t n : data.order)
    {
        world[n] = nodes[n].parent < 0 ? Local(nodes[n]) : Multiply(world[nodes[n].parent], Local(nodes[n]));
    }
    triangles.clear();
    triangles.reserve(data.triangles);
    for (const auto& instance : data.instances)
    {
        std::vector<Matrix> palette;
        if (instance.skin >= 0)
        {
            const auto& skin = data.skins[instance.skin];
            for (size_t j = 0; j < skin.joints.size(); ++j)
            {
                // Output is already scene space: do not apply the mesh node a second time.
                palette.push_back(Multiply(world[skin.joints[j]], skin.inverseBind[j]));
            }
        }
        for (const auto& primitive : data.meshes[instance.mesh])
        {
            std::vector<AssetVector> positions;
            positions.reserve(primitive.vertices.size());
            for (const auto& vertex : primitive.vertices)
            {
                AssetVector position;
                if (palette.empty())
                {
                    position = Transform(world[instance.node], vertex.position);
                }
                else
                {
                    float sum = 0;
                    for (size_t c = 0; c < 8; ++c)
                    {
                        const float weight = vertex.weights[c];
                        if (weight <= 0)
                        {
                            continue;
                        }
                        const auto p = Transform(palette[vertex.joints[c]], vertex.position);
                        position.x += p.x * weight;
                        position.y += p.y * weight;
                        position.z += p.z * weight;
                        sum += weight;
                    }
                    position.x /= sum;
                    position.y /= sum;
                    position.z /= sum;
                }
                positions.push_back(position);
            }
            for (size_t i = 0; i < primitive.indices.size(); i += 3)
            {
                triangles.push_back({{positions[primitive.indices[i]],
                                      positions[primitive.indices[i + 1]],
                                      positions[primitive.indices[i + 2]]},
                                     primitive.material});
            }
        }
    }
}
