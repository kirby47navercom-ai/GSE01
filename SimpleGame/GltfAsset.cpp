#include "stdafx.h"
#include "GltfAsset.h"
#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable : 4996)
#endif
#include "Dependencies/AssetLoading/cgltf.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>

namespace Assets
{
    namespace
    {
        void Require(bool condition, const char* message)
        {
            if (!condition)
            {
                throw std::runtime_error(message);
            }
        }

        bool Finite(const Float4& value)
        {
            return std::all_of(value.begin(),
                value.end(),
                [](float v)
                {
                    return std::isfinite(v);
                });
        }

        Float4 Normalize(Float4 q)
        {
            float length = 0;
            for (float v : q)
            {
                length += v * v;
            }
            Require(length > 1.e-12f && std::isfinite(length), "Invalid animation quaternion");
            for (auto& v : q)
            {
                v /= std::sqrt(length);
            }
            return q;
        }

        Float4 Slerp(Float4 a, Float4 b, float t)
        {
            a = Normalize(a);
            b = Normalize(b);
            float dot = std::inner_product(a.begin(), a.end(), b.begin(), 0.f);
            if (dot < 0)
            {
                for (auto& v : b)
                {
                    v = -v;
                }
                dot = -dot;
            }
            float left = 1 - t, right = t;
            if (dot < .9995f)
            {
                const float angle = std::acos(std::clamp(dot, -1.f, 1.f));
                left = std::sin((1 - t) * angle) / std::sin(angle);
                right = std::sin(t * angle) / std::sin(angle);
            }
            Float4 result{};
            for (int i = 0; i < 4; ++i)
            {
                result[i] = a[i] * left + b[i] * right;
            }
            return Normalize(result);
        }

        M4 Transform(const Node& node)
        {
            if (node.matrixTransform)
            {
                return node.matrix;
            }
            const auto q = Normalize(node.rotation);
            const float x = q[0], y = q[1], z = q[2], w = q[3];
            M4 result = M4::Identity();
            result.v = {(1 - 2 * (y * y + z * z)) * node.scale[0],
                (2 * (x * y + z * w)) * node.scale[0],
                (2 * (x * z - y * w)) * node.scale[0],
                0,
                (2 * (x * y - z * w)) * node.scale[1],
                (1 - 2 * (x * x + z * z)) * node.scale[1],
                (2 * (y * z + x * w)) * node.scale[1],
                0,
                (2 * (x * z + y * w)) * node.scale[2],
                (2 * (y * z - x * w)) * node.scale[2],
                (1 - 2 * (x * x + y * y)) * node.scale[2],
                0,
                node.translation[0],
                node.translation[1],
                node.translation[2],
                1};
            return result;
        }

        Float4 Read(const cgltf_accessor* accessor, size_t index, int components)
        {
            Float4 result{};
            Require(accessor && index < accessor->count
                        && cgltf_accessor_read_float(accessor, index, result.data(), components),
                "Invalid GLB accessor");
            Require(Finite(result), "Non-finite GLB accessor");
            return result;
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

        Float4 Interpolate(const Track& track, float time)
        {
            const bool cubic = track.interpolation == Interpolation::CubicSpline;
            const auto value = [&](size_t index)
            {
                return track.values[index * (cubic ? 3 : 1) + (cubic ? 1 : 0)];
            };
            if (time <= track.times.front())
            {
                return value(0);
            }
            if (time >= track.times.back())
            {
                return value(track.times.size() - 1);
            }
            const size_t next = std::upper_bound(track.times.begin(), track.times.end(), time) - track.times.begin();
            const size_t first = next - 1;
            const float span = track.times[next] - track.times[first], t = (time - track.times[first]) / span;
            const auto a = value(first), b = value(next);
            if (track.interpolation == Interpolation::Step)
            {
                return a;
            }
            if (!cubic && track.path == TrackPath::Rotation)
            {
                return Slerp(a, b, t);
            }
            Float4 result{};
            for (int i = 0; i < 4; ++i)
            {
                result[i] = cubic ? (2 * t * t * t - 3 * t * t + 1) * a[i]
                                        + (t * t * t - 2 * t * t + t) * span * track.values[first * 3 + 2][i]
                                        + (-2 * t * t * t + 3 * t * t) * b[i]
                                        + (t * t * t - t * t) * span * track.values[next * 3][i]
                                  : a[i] * (1 - t) + b[i] * t;
            }
            return track.path == TrackPath::Rotation ? Normalize(result) : result;
        }

        V3 Point(const M4& matrix, V3 p)
        {
            return {matrix.v[0] * p.x + matrix.v[4] * p.y + matrix.v[8] * p.z + matrix.v[12],
                matrix.v[1] * p.x + matrix.v[5] * p.y + matrix.v[9] * p.z + matrix.v[13],
                matrix.v[2] * p.x + matrix.v[6] * p.y + matrix.v[10] * p.z + matrix.v[14]};
        }
    }

    bool SampleNodes(const Model& model, int clipIndex, float seconds, std::vector<M4>& output)
    {
        try
        {
            Require(std::isfinite(seconds) && clipIndex >= -1 && clipIndex < static_cast<int>(model.clips.size()),
                "Invalid animation sample");
            auto nodes = model.nodes;
            if (clipIndex >= 0)
            {
                const auto& clip = model.clips[clipIndex];
                float time = std::clamp(seconds, 0.f, clip.duration);
                if (clip.loop && clip.duration > 0)
                {
                    time = std::fmod((std::max)(0.f, seconds), clip.duration);
                }
                time += clip.start;
                for (const auto& track : clip.tracks)
                {
                    const auto value = Interpolate(track, time);
                    auto& node = nodes[track.node];
                    if (track.path == TrackPath::Translation)
                    {
                        node.translation = value;
                    }
                    else if (track.path == TrackPath::Rotation)
                    {
                        node.rotation = value;
                    }
                    else
                    {
                        node.scale = value;
                    }
                }
            }
            std::vector<M4> world(nodes.size());
            for (const int index : model.nodeOrder)
            {
                world[index] = nodes[index].parent < 0 ? Transform(nodes[index])
                                                       : world[nodes[index].parent] * Transform(nodes[index]);
                for (const float value : world[index].v)
                {
                    Require(std::isfinite(value), "Non-finite node transform");
                }
            }
            output = std::move(world);
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    bool LoadGlb(const std::filesystem::path& file, Model& output, std::string& error)
    {
        try
        {
            std::ifstream input(file, std::ios::binary | std::ios::ate);
            Require(input.good() && input.tellg() >= 20 && input.tellg() <= 64 * 1024 * 1024,
                "GLB missing or exceeds 64 MiB");
            std::vector<char> bytes(static_cast<size_t>(input.tellg()));
            input.seekg(0);
            Require(static_cast<bool>(input.read(bytes.data(), bytes.size())), "Truncated GLB");
            cgltf_options options{};
            cgltf_data* raw = nullptr;
            Require(
                cgltf_parse(&options, bytes.data(), bytes.size(), &raw) == cgltf_result_success, "GLB parse failed");
            std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
            Require(data->file_type == cgltf_file_type_glb && data->nodes_count > 0 && data->nodes_count <= 2048
                        && data->skins_count <= 32 && data->animations_count <= 128 && data->materials_count <= 256,
                "Unsupported GLB structure or resource limits");
            Require(
                data->extensions_required_count == 0, "Required GLB extension is not supported; export plain glTF 2.0");
            for (size_t i = 0; i < data->buffers_count; ++i)
            {
                Require(!data->buffers[i].uri, "GLB must embed buffers");
            }
            Require(cgltf_load_buffers(&options, data.get(), nullptr) == cgltf_result_success
                        && cgltf_validate(data.get()) == cgltf_result_success,
                "GLB buffers or accessors are invalid");
            Model model;
            model.nodes.reserve(data->nodes_count);
            std::vector<int> depths;
            for (size_t i = 0; i < data->nodes_count; ++i)
            {
                const auto& source = data->nodes[i];
                Node node;
                node.name = source.name ? source.name : "node-" + std::to_string(i);
                node.parent = source.parent ? static_cast<int>(source.parent - data->nodes) : -1;
                std::copy_n(source.translation, 3, node.translation.begin());
                std::copy_n(source.rotation, 4, node.rotation.begin());
                std::copy_n(source.scale, 3, node.scale.begin());
                node.matrixTransform = source.has_matrix != 0;
                std::copy_n(source.matrix, 16, node.matrix.v.begin());
                Require(Finite(node.translation) && Finite(node.rotation) && Finite(node.scale), "Non-finite node TRS");
                for (float v : node.matrix.v)
                {
                    Require(std::isfinite(v), "Non-finite node matrix");
                }
                int depth = 0;
                for (auto parent = source.parent; parent; parent = parent->parent)
                {
                    Require(++depth <= 128, "Cyclic or excessively deep node hierarchy");
                }
                depths.push_back(depth);
                model.nodeOrder.push_back(static_cast<int>(i));
                model.nodes.push_back(std::move(node));
            }
            std::stable_sort(model.nodeOrder.begin(),
                model.nodeOrder.end(),
                [&](int a, int b)
                {
                    return depths[a] < depths[b];
                });
            std::vector<int> skinOffsets;
            for (size_t i = 0; i < data->skins_count; ++i)
            {
                const auto& skin = data->skins[i];
                Require(skin.joints_count > 0 && skin.joints_count <= 256, "Skin exceeds 256 joints");
                skinOffsets.push_back(static_cast<int>(model.joints.size()));
                for (size_t j = 0; j < skin.joints_count; ++j)
                {
                    Joint joint;
                    joint.node = static_cast<int>(skin.joints[j] - data->nodes);
                    if (skin.inverse_bind_matrices)
                    {
                        Require(
                            cgltf_accessor_read_float(skin.inverse_bind_matrices, j, joint.inverseBind.v.data(), 16),
                            "Invalid inverse bind matrix");
                        for (float v : joint.inverseBind.v)
                        {
                            Require(std::isfinite(v), "Non-finite inverse bind matrix");
                        }
                    }
                    model.joints.push_back(joint);
                }
            }
            std::vector<int> staticJoints(data->nodes_count, -1);
            for (size_t i = 0; i < data->images_count; ++i)
            {
                const auto& image = data->images[i];
                Require(image.buffer_view && !image.uri && image.buffer_view->size > 0
                            && image.buffer_view->size <= 32 * 1024 * 1024 && image.mime_type
                            && (std::strcmp(image.mime_type, "image/png") == 0
                                || std::strcmp(image.mime_type, "image/jpeg") == 0),
                    "Texture must be an embedded PNG or JPEG");
                const auto* encoded = cgltf_buffer_view_data(image.buffer_view);
                Require(encoded, "Missing embedded image");
                model.images.emplace_back(encoded, encoded + image.buffer_view->size);
            }
            for (size_t i = 0; i < data->materials_count; ++i)
            {
                const auto& source = data->materials[i];
                Material material;
                material.name = source.name ? source.name : "material-" + std::to_string(i);
                material.roughness = source.pbr_metallic_roughness.roughness_factor;
                material.metallic = source.pbr_metallic_roughness.metallic_factor;
                Require(material.roughness >= 0 && material.roughness <= 1 && material.metallic >= 0
                            && material.metallic <= 1, "Invalid PBR factors");
                std::copy_n(source.pbr_metallic_roughness.base_color_factor, 4, material.color.begin());
                Require(Finite(material.color), "Non-finite material color");
                for (float value : material.color)
                {
                    Require(value >= 0 && value <= 1, "Base color factor is outside [0,1]");
                }
                material.emission = {source.emissive_factor[0], source.emissive_factor[1], source.emissive_factor[2]};
                Require(std::isfinite(material.emission.x) && std::isfinite(material.emission.y)
                            && std::isfinite(material.emission.z) && material.emission.x >= 0
                            && material.emission.y >= 0 && material.emission.z >= 0,
                    "Invalid emissive factor");
                material.blend = source.alpha_mode == cgltf_alpha_mode_blend;
                material.alphaCutoff = source.alpha_mode == cgltf_alpha_mode_mask ? source.alpha_cutoff : 0;
                Require(std::isfinite(material.alphaCutoff) && material.alphaCutoff >= 0 && material.alphaCutoff <= 1,
                    "Invalid alpha cutoff");
                const auto& texture = source.pbr_metallic_roughness.base_color_texture;
                if (texture.texture)
                {
                    Require(texture.texture->image && texture.texcoord == 0 && !texture.has_transform,
                        "Base color needs TEXCOORD_0 without texture transforms");
                    material.image = static_cast<int>(texture.texture->image - data->images);
                }
                model.materials.push_back(std::move(material));
            }
            const int defaultMaterial = static_cast<int>(model.materials.size());
            model.materials.emplace_back();
            size_t totalVertices = 0;
            const cgltf_scene* scene = data->scene ? data->scene : data->scenes_count ? &data->scenes[0] : nullptr;
            for (size_t n = 0; n < data->nodes_count; ++n)
            {
                const auto& node = data->nodes[n];
                if (!node.mesh)
                {
                    continue;
                }
                if (scene)
                {
                    const cgltf_node* root = &node;
                    while (root->parent)
                    {
                        root = root->parent;
                    }
                    bool included = false;
                    for (size_t i = 0; i < scene->nodes_count; ++i)
                    {
                        included = included || scene->nodes[i] == root;
                    }
                    if (!included)
                    {
                        continue;
                    }
                }
                for (size_t p = 0; p < node.mesh->primitives_count; ++p)
                {
                    const auto& primitive = node.mesh->primitives[p];
                    Require(primitive.type == cgltf_primitive_type_triangles && !primitive.has_draco_mesh_compression
                                && !primitive.targets_count,
                        "Only uncompressed triangles without morph targets are supported");
                    const auto* positions = Attribute(primitive, cgltf_attribute_type_position);
                    const auto* normals = Attribute(primitive, cgltf_attribute_type_normal);
                    const auto* uv = Attribute(primitive, cgltf_attribute_type_texcoord);
                    const auto* joints = Attribute(primitive, cgltf_attribute_type_joints);
                    const auto* weights = Attribute(primitive, cgltf_attribute_type_weights);
                    Require(!primitive.indices
                                || (primitive.indices->type == cgltf_type_scalar && !primitive.indices->normalized
                                    && (primitive.indices->component_type == cgltf_component_type_r_8u
                                        || primitive.indices->component_type == cgltf_component_type_r_16u
                                        || primitive.indices->component_type == cgltf_component_type_r_32u)),
                        "Invalid index accessor type");
                    Require(positions && positions->type == cgltf_type_vec3 && positions->count <= 1500000,
                        "Missing or invalid POSITION");
                    Require(!normals || (normals->type == cgltf_type_vec3 && normals->count == positions->count),
                        "Invalid NORMAL");
                    Require(
                        !uv || (uv->type == cgltf_type_vec2 && uv->count == positions->count), "Invalid TEXCOORD_0");
                    Require(!Attribute(primitive, cgltf_attribute_type_joints, 1)
                                && !Attribute(primitive, cgltf_attribute_type_weights, 1),
                        "More than four skin influences are unsupported");
                    if (node.skin)
                    {
                        Require(joints && weights && joints->type == cgltf_type_vec4 && weights->type == cgltf_type_vec4
                                    && joints->count == positions->count && weights->count == positions->count,
                            "Skinned mesh requires matching JOINTS_0 and WEIGHTS_0");
                    }
                    else if (staticJoints[n] < 0)
                    {
                        staticJoints[n] = static_cast<int>(model.joints.size());
                        model.joints.push_back({static_cast<int>(n), M4::Identity()});
                    }
                    const size_t count = primitive.indices ? primitive.indices->count : positions->count;
                    totalVertices += count;
                    Require(
                        count > 0 && count % 3 == 0 && totalVertices <= 1500000, "Invalid or oversized triangle list");
                    Part part;
                    part.name = node.name ? node.name : node.mesh->name ? node.mesh->name : "mesh-" + std::to_string(n);
                    part.material =
                        primitive.material ? static_cast<int>(primitive.material - data->materials) : defaultMaterial;
                    std::vector<int> remap;
                    if (primitive.indices && normals)
                    {
                        remap.assign(positions->count, -1);
                        part.indices.reserve(count);
                    }
                    part.vertices.reserve(remap.empty() ? count : (std::min)(count, remap.size()));
                    for (size_t i = 0; i < count; ++i)
                    {
                        const size_t index = primitive.indices ? cgltf_accessor_read_index(primitive.indices, i) : i;
                        Require(index < positions->count, "Triangle index outside vertex array");
                        if (!remap.empty())
                        {
                            if (remap[index] >= 0)
                            {
                                part.indices.push_back(static_cast<unsigned>(remap[index]));
                                continue;
                            }
                            remap[index] = static_cast<int>(part.vertices.size());
                            part.indices.push_back(static_cast<unsigned>(remap[index]));
                        }
                        const auto pos = Read(positions, index, 3);
                        Vertex vertex;
                        vertex.position = {pos[0], pos[1], pos[2]};
                        if (normals)
                        {
                            const auto normal = Read(normals, index, 3);
                            const float norm = normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2];
                            Require(std::isfinite(norm) && norm > 1.e-12f, "Zero vertex normal");
                            vertex.normal = World3D::Unit({normal[0], normal[1], normal[2]});
                        }
                        if (uv)
                        {
                            const auto tex = Read(uv, index, 2);
                            vertex.u = tex[0];
                            vertex.v = tex[1];
                        }
                        Require(model.materials[part.material].image < 0 || uv, "Textured mesh has no UVs");
                        if (node.skin)
                        {
                            cgltf_uint indices[4]{};
                            Require(cgltf_accessor_read_uint(joints, index, indices, 4), "Invalid joint accessor");
                            vertex.weights = Read(weights, index, 4);
                            float sum = 0;
                            for (int j = 0; j < 4; ++j)
                            {
                                Require(indices[j] < node.skin->joints_count && vertex.weights[j] >= 0,
                                    "Invalid joint or weight");
                                vertex.joints[j] =
                                    static_cast<float>(skinOffsets[node.skin - data->skins] + indices[j]);
                                sum += vertex.weights[j];
                            }
                            Require(sum > .00001f, "Skin weights sum to zero");
                            for (auto& weight : vertex.weights)
                            {
                                weight /= sum;
                            }
                        }
                        else
                        {
                            vertex.joints[0] = static_cast<float>(staticJoints[n]);
                        }
                        part.vertices.push_back(vertex);
                    }
                    if (!normals)
                    {
                        for (size_t i = 0; i < part.vertices.size(); i += 3)
                        {
                            const V3 normal =
                                World3D::Unit(World3D::Cross(part.vertices[i + 1].position - part.vertices[i].position,
                                    part.vertices[i + 2].position - part.vertices[i].position));
                            Require(World3D::Dot(normal, normal) > .5f, "Degenerate unnormalled triangle");
                            for (size_t j = 0; j < 3; ++j)
                            {
                                part.vertices[i + j].normal = normal;
                            }
                        }
                    }
                    model.parts.push_back(std::move(part));
                }
            }
            Require(!model.parts.empty() && model.joints.size() <= 2048, "Empty asset or excessive palette size");
            for (size_t i = 0; i < data->animations_count; ++i)
            {
                const auto& animation = data->animations[i];
                Clip clip;
                clip.name = animation.name ? animation.name : "clip-" + std::to_string(i);
                Require(std::none_of(model.clips.begin(),
                            model.clips.end(),
                            [&](const Clip& c)
                            {
                                return c.name == clip.name;
                            }),
                    "Duplicate clip name");
                clip.loop = clip.name != "jump" && clip.name.rfind("turn-", 0) != 0 && clip.name != "attack"
                            && clip.name != "death";
                clip.start = std::numeric_limits<float>::max();
                float end = 0;
                for (size_t j = 0; j < animation.channels_count; ++j)
                {
                    const auto& channel = animation.channels[j];
                    const auto& sampler = *channel.sampler;
                    Require(channel.target_node && !channel.target_node->has_matrix
                                && channel.target_path != cgltf_animation_path_type_weights,
                        "Unsupported animation target");
                    Track track;
                    track.node = static_cast<int>(channel.target_node - data->nodes);
                    track.path = channel.target_path == cgltf_animation_path_type_translation ? TrackPath::Translation
                                 : channel.target_path == cgltf_animation_path_type_rotation  ? TrackPath::Rotation
                                                                                              : TrackPath::Scale;
                    track.interpolation = sampler.interpolation == cgltf_interpolation_type_step ? Interpolation::Step
                                          : sampler.interpolation == cgltf_interpolation_type_cubic_spline
                                              ? Interpolation::CubicSpline
                                              : Interpolation::Linear;
                    Require(sampler.input && sampler.output && sampler.input->type == cgltf_type_scalar
                                && sampler.input->count > 0 && sampler.input->count <= 20000
                                && sampler.output->type
                                       == (track.path == TrackPath::Rotation ? cgltf_type_vec4 : cgltf_type_vec3)
                                && sampler.output->count
                                       == sampler.input->count
                                              * (track.interpolation == Interpolation::CubicSpline ? 3 : 1),
                        "Invalid animation sampler");
                    for (size_t k = 0; k < sampler.input->count; ++k)
                    {
                        const float time = Read(sampler.input, k, 1)[0];
                        Require(time >= 0 && (track.times.empty() || time > track.times.back()),
                            "Animation times must increase");
                        track.times.push_back(time);
                    }
                    for (size_t k = 0; k < sampler.output->count; ++k)
                    {
                        track.values.push_back(Read(sampler.output, k, track.path == TrackPath::Rotation ? 4 : 3));
                    }
                    clip.start = (std::min)(clip.start, track.times.front());
                    end = (std::max)(end, track.times.back());
                    clip.tracks.push_back(std::move(track));
                }
                Require(!clip.tracks.empty() && end - clip.start <= 120, "Empty clip or clip longer than 120 seconds");
                clip.duration = end - clip.start;
                model.clips.push_back(std::move(clip));
            }
            std::vector<M4> world;
            Require(SampleNodes(model, -1, 0, world), "Invalid bind transforms");
            model.low = {1.e20f, 1.e20f, 1.e20f};
            model.high = {-1.e20f, -1.e20f, -1.e20f};
            for (const auto& part : model.parts)
            {
                for (const auto& vertex : part.vertices)
                {
                    V3 p{};
                    for (int j = 0; j < 4; ++j)
                    {
                        if (vertex.weights[j] > 0)
                        {
                            const auto& joint = model.joints[static_cast<size_t>(vertex.joints[j])];
                            p = p + Point(world[joint.node] * joint.inverseBind, vertex.position) * vertex.weights[j];
                        }
                    }
                    Require(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "Invalid model bounds");
                    model.low = {
                        (std::min)(model.low.x, p.x), (std::min)(model.low.y, p.y), (std::min)(model.low.z, p.z)};
                    model.high = {
                        (std::max)(model.high.x, p.x), (std::max)(model.high.y, p.y), (std::max)(model.high.z, p.z)};
                }
            }
            output = std::move(model);
            error.clear();
            return true;
        }
        catch (const std::exception& exception)
        {
            error = exception.what();
            return false;
        }
    }

    bool BakePoses(const Model& model, float fps, PoseAtlas& output, std::string& error)
    {
        try
        {
            Require(std::isfinite(fps) && fps >= 1 && fps <= 120 && !model.joints.empty(),
                "Invalid pose baking parameters");
            PoseAtlas atlas;
            atlas.bones = static_cast<int>(model.joints.size());
            const auto append = [&](int clip, float time)
            {
                Require((atlas.matrices.size() + model.joints.size()) * sizeof(M4) <= 64 * 1024 * 1024,
                    "Pose atlas exceeds 64 MiB");
                std::vector<M4> world;
                Require(SampleNodes(model, clip, time, world), "Animation sample failed");
                for (const auto& joint : model.joints)
                {
                    atlas.matrices.push_back(world[joint.node] * joint.inverseBind);
                }
                ++atlas.frames;
            };
            append(-1, 0);
            for (size_t i = 0; i < model.clips.size(); ++i)
            {
                const auto& clip = model.clips[i];
                const int count = (std::max)(2, static_cast<int>(std::ceil(clip.duration * fps)) + 1);
                atlas.clips.push_back({clip.name, atlas.frames, count, clip.duration, clip.loop});
                for (int frame = 0; frame < count; ++frame)
                {
                    // Keep the endpoint for one-shots; looping samples wrap naturally.
                    append(static_cast<int>(i), clip.duration * frame / (count - 1));
                }
            }
            output = std::move(atlas);
            error.clear();
            return true;
        }
        catch (const std::exception& exception)
        {
            error = exception.what();
            return false;
        }
    }

    std::array<float, 4> Frames(const PoseAtlas& atlas, const std::string& name, float seconds)
    {
        const auto clip = std::find_if(atlas.clips.begin(),
            atlas.clips.end(),
            [&](const BakedClip& c)
            {
                return c.name == name;
            });
        if (clip == atlas.clips.end() || !std::isfinite(seconds) || clip->duration <= 0)
        {
            return {0, 0, 0, 1};
        }
        float time = (std::max)(0.f, seconds);
        time = clip->loop ? std::fmod(time, clip->duration) : (std::min)(time, clip->duration);
        const float frame = time / clip->duration * (clip->frames - 1);
        const int first = static_cast<int>(frame);
        return {static_cast<float>(clip->first + first),
            static_cast<float>(clip->first + (std::min)(first + 1, clip->frames - 1)),
            frame - first,
            1};
    }
}
