// SPDX-License-Identifier: GPL-3.0-or-later
#include "vr/vr_helmet.h"
#include "vr/vr_helmet_shell.h"
#include "vr/vr_settings.h"
#include "vr/vr_view.h"

#include "GuiSys/CGuiFrame.hpp"
#include "GuiSys/CGuiModel.hpp"
#include "Kyoto/Basics/CBasics.hpp"
#include "Kyoto/Graphics/CCubeMaterial.hpp"
#include "Kyoto/Graphics/CCubeModel.hpp"
#include "Kyoto/Graphics/CCubeSurface.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Graphics/CTexture.hpp"
#include "Kyoto/Math/CTransform4f.hpp"
#include "port_log.h"

#include <aurora/gfx.h>
#include <dolphin/gx/GXAurora.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <vector>

namespace PortVr {
namespace {

using HelmetShell::Half;
using HelmetShell::Mesh;
using HelmetShell::Shell;
using HelmetShell::Triangle;
using HelmetShell::Vertex;

// The helmet frame's widgets that are cut off at the picture's edges, by both games' names.
enum class Part { Brow, Cheeks, Trim };
struct PartName {
    const char* name;
    Part part;
};
constexpr PartName kParts[] = {
    {"model_tophel3", Part::Brow},         {"model_bottomhel", Part::Cheeks},
    {"model_helmetbottom", Part::Cheeks},  {"model_glass", Part::Trim},
    {"model_bottomglare", Part::Trim},     {"model_topglare", Part::Trim},
    {"model_lighthole", Part::Trim},       {"model_lighthole_dark", Part::Trim},
    {"model_lightholebottom", Part::Trim}, {"model_lightholebottom_dark", Part::Trim},
};

constexpr uint32_t kPositionNormal = 0xf;  // 16-bit position and normal indices
constexpr uint32_t kTexture = 0x300;       // and texture coordinate 0's
constexpr size_t kSurfaceHeader = 0x40;    // a surface's header without extra data, on disc and here
constexpr int kDrawsBeforeFree = 8;        // the GPU may still read what the last frames drew

uint32_t ReadU32(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, sizeof(v));
    return CBasics::SwapBytes(v);
}
uint16_t ReadU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }
float ReadF32(const uint8_t* p) {
    const uint32_t v = ReadU32(p);
    float f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}
void WriteU32(uint8_t* p, uint32_t v) {
    v = CBasics::SwapBytes(v);
    std::memcpy(p, &v, sizeof(v));
}
void WriteU16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v);
}
void WriteF32(uint8_t* p, float f) {
    uint32_t v;
    std::memcpy(&v, &f, sizeof(v));
    WriteU32(p, v);
}

bool HasBaseIndices(const CCubeSurface& surface) {
    uint base[CCubeSurface::kPB_Count];
    return surface.PortBaseIndices(base);
}

// A loaded model as plain triangles, in the order it draws.
struct Source {
    Mesh mesh;
    int format = 0; // the display lists' vertex format
    struct Look {
        uint32_t vertex = 0;
        std::array<float, 3> center{}, normal{}; // what a surface tells its material's reflection
    };
    std::map<int, Look> looks; // by material
};

// Nothing for a model with anything the helmet's models don't have.
std::optional<Source> Read(const CCubeModel& model) {
    const CCubeModel::ModelInstance& arrays = model.GetModelInstance();
    const auto* positions = static_cast<const uint8_t*>(arrays.GetVertexPointer());
    const auto* normals = static_cast<const uint8_t*>(arrays.GetNormalPointer());
    const auto* uvs = static_cast<const uint8_t*>(arrays.GetTCPointer());
    const bool packed = (model.GetModelFlags() & 1) != 0;
    const size_t normal_size = packed ? 6 : 12;
    const size_t position_count = arrays.GetVertexSize() / 12, normal_count = arrays.GetNormalSize() / normal_size;
    const size_t uv_count = arrays.GetTCSize() / 8;
    if (positions == nullptr || normals == nullptr || model.HasNbtNormals()) {
        return std::nullopt;
    }
    Source source;
    bool first = true;
    for (int list = 0; list < 2; ++list) {
        CCubeSurface surface = list == 0 ? model.GetNormalSurfaces() : model.GetAlphaSurfaces();
        for (; surface.IsValid(); surface = surface.GetNextSurface()) {
            const int index = static_cast<int>(surface.GetMaterialIndex());
            const CCubeMaterial material = model.GetMaterialByIndex(index);
            const uint32_t vertex = material.GetVertexDesc();
            const bool textured = (vertex & kTexture) == kTexture;
            if ((vertex & ~kTexture) != kPositionNormal || (!textured && (vertex & kTexture) != 0) ||
                (textured && uvs == nullptr) || material.IsFlagSet(kStateFlag_LightmapUvArray) ||
                material.IsFlagSet(kStateFlag_PortPBR) || surface.PortVisorWord() != 0 || HasBaseIndices(surface)) {
                return std::nullopt;
            }
            const CVector3f center = surface.GetCenter();
            const CUnitVector3f normal = surface.GetNormalHint();
            source.looks.try_emplace(index, Source::Look{vertex,
                                                         {center.GetX(), center.GetY(), center.GetZ()},
                                                         {normal.GetX(), normal.GetY(), normal.GetZ()}});
            const size_t stride = textured ? 6 : 4;
            const auto* at = static_cast<const uint8_t*>(static_cast<const void*>(surface.GetDisplayList()));
            const uint8_t* const end = at + surface.GetDisplayListSize();
            while (at < end) {
                if (*at == 0) {
                    ++at;
                    continue;
                }
                const int primitive = *at & 0xf8, format = *at & 7;
                if (end - at < 3 || (!first && format != source.format)) return std::nullopt;
                source.format = format;
                first = false;
                const size_t count = ReadU16(at + 1);
                at += 3;
                if (static_cast<size_t>(end - at) < count * stride) return std::nullopt;
                std::vector<Vertex> corners(count);
                for (Vertex& v : corners) {
                    const size_t p = ReadU16(at), n = ReadU16(at + 2), t = textured ? ReadU16(at + 4) : 0;
                    at += stride;
                    if (p >= position_count || n >= normal_count || (textured && t >= uv_count)) return std::nullopt;
                    for (int k = 0; k < 3; ++k) {
                        v.pos[k] = ReadF32(positions + p * 12 + k * 4);
                        v.nrm[k] = packed ? static_cast<int16_t>(ReadU16(normals + n * 6 + k * 2)) / 16384.0f
                                          : ReadF32(normals + n * 12 + k * 4);
                    }
                    for (int k = 0; textured && k < 2; ++k) v.uv[k] = ReadF32(uvs + t * 8 + k * 4);
                }
                const auto add = [&](size_t a, size_t b, size_t c) {
                    source.mesh.push_back({index, {corners[a], corners[b], corners[c]}});
                };
                switch (primitive) {
                case 0x80: // quads
                    for (size_t i = 0; i + 3 < count; i += 4) add(i, i + 1, i + 2), add(i, i + 2, i + 3);
                    break;
                case 0x90: // triangles
                    for (size_t i = 0; i + 2 < count; i += 3) add(i, i + 1, i + 2);
                    break;
                case 0x98: // strip
                    for (size_t i = 0; i + 2 < count; ++i) i & 1 ? add(i + 1, i, i + 2) : add(i, i + 1, i + 2);
                    break;
                case 0xa0: // fan
                    for (size_t i = 1; i + 1 < count; ++i) add(0, i, i + 1);
                    break;
                default:
                    return std::nullopt;
                }
            }
        }
    }
    return source;
}

struct alignas(32) Block {
    uint8_t bytes[32];
};
size_t Rounded(size_t bytes) { return (bytes + 31) / 32 * 32; }

// A model of the game's own kind, on its host's materials and textures.
struct FullModel {
    std::vector<Block> data; // the vertex arrays, then the surfaces
    rstl::vector<void*> surfaces;
    std::unique_ptr<CCubeModel> model;
};

std::unique_ptr<FullModel> Build(const CCubeModel& host, const Source& source, const Mesh& mesh) {
    // Vertices the triangles share are stored once.
    std::map<std::array<float, 8>, uint16_t> known;
    std::vector<const Vertex*> vertices;
    std::vector<uint16_t> corners;
    corners.reserve(mesh.size() * 3);
    for (const Triangle& triangle : mesh) {
        for (const Vertex& v : triangle.v) {
            const auto [it, added] =
                known.try_emplace({v.pos[0], v.pos[1], v.pos[2], v.nrm[0], v.nrm[1], v.nrm[2], v.uv[0], v.uv[1]},
                                  static_cast<uint16_t>(vertices.size()));
            if (added) vertices.push_back(&v);
            corners.push_back(it->second);
        }
    }
    if (mesh.empty() || vertices.size() > 0xffff) return nullptr;
    // One surface a run of one material, at most as many vertices as a display list's command holds.
    struct Run {
        size_t begin, end;
        size_t stride;
        size_t list_size() const { return Rounded(3 + (end - begin) * 3 * stride); }
    };
    constexpr size_t kTrianglesPerRun = 0xffff / 3;
    std::vector<Run> runs;
    for (size_t i = 0; i < mesh.size(); ++i) {
        if (runs.empty() || mesh[i].material != mesh[runs.back().begin].material ||
            i - runs.back().begin >= kTrianglesPerRun) {
            const auto look = source.looks.find(mesh[i].material);
            if (look == source.looks.end()) return nullptr;
            runs.push_back({i, i, (look->second.vertex & kTexture) != 0 ? size_t{6} : size_t{4}});
        }
        runs.back().end = i + 1;
    }

    const bool packed = (host.GetModelFlags() & 1) != 0;
    const size_t positions_size = vertices.size() * 12, normals_size = vertices.size() * (packed ? 6 : 12);
    const size_t uvs_size = vertices.size() * 8;
    size_t total = Rounded(positions_size) + Rounded(normals_size) + Rounded(uvs_size);
    for (const Run& run : runs) total += kSurfaceHeader + run.list_size();

    auto full = std::make_unique<FullModel>();
    full->data.resize(total / sizeof(Block)); // zeros: a display list's padding
    uint8_t* const positions = full->data[0].bytes;
    uint8_t* const normals = positions + Rounded(positions_size);
    uint8_t* const uvs = normals + Rounded(normals_size);
    for (size_t i = 0; i < vertices.size(); ++i) {
        const Vertex& v = *vertices[i];
        for (size_t k = 0; k < 3; ++k) {
            WriteF32(positions + i * 12 + k * 4, v.pos[k]);
            if (packed) {
                const float unit = std::fmax(-1.0f, std::fmin(1.0f, v.nrm[k]));
                WriteU16(normals + i * 6 + k * 2,
                         static_cast<uint16_t>(static_cast<int16_t>(std::lround(unit * 16384.0f))));
            } else {
                WriteF32(normals + i * 12 + k * 4, v.nrm[k]);
            }
        }
        for (size_t k = 0; k < 2; ++k) WriteF32(uvs + i * 8 + k * 4, v.uv[k]);
    }

    uint8_t* at = uvs + Rounded(uvs_size);
    full->surfaces.reserve(static_cast<int>(runs.size()));
    for (const Run& run : runs) {
        const int material = mesh[run.begin].material;
        const Source::Look& look = source.looks.at(material);
        // The disc's header, for the game to convert as it does its own.
        for (size_t k = 0; k < 3; ++k) {
            WriteF32(at + k * 4, look.center[k]);
            WriteF32(at + 0x20 + k * 4, look.normal[k]);
        }
        WriteU32(at + 0xc, static_cast<uint32_t>(material));
        WriteU32(at + 0x10, static_cast<uint32_t>(run.list_size()));
        CCubeSurface::ConvertSurfaceHeader(at);
        full->surfaces.push_back(at);
        uint8_t* list = at + kSurfaceHeader;
        *list = static_cast<uint8_t>(0x90 | source.format);
        WriteU16(list + 1, static_cast<uint16_t>((run.end - run.begin) * 3));
        list += 3;
        for (size_t c = run.begin * 3; c < run.end * 3; ++c, list += run.stride) {
            for (size_t k = 0; k < run.stride; k += 2) WriteU16(list + k, corners[c]);
        }
        at += kSurfaceHeader + run.list_size();
    }

    const CCubeModel::ModelInstance& arrays = host.GetModelInstance();
    full->model.reset(new CCubeModel(
        &full->surfaces, const_cast<rstl::vector<TCachedToken<CTexture>>*>(&host.GetTextures()),
        arrays.GetMaterialPointer(), positions, normals, arrays.GetColorPointer(), uvs, nullptr, host.GetBoundingBox(),
        host.GetModelFlags(), false, host.GetModelIndex(), static_cast<uint>(positions_size),
        static_cast<uint>(normals_size), arrays.GetColorSize(), static_cast<uint>(uvs_size), 0));
    return full;
}

struct Entry {
    const CGuiModel* widget = nullptr;
    const CCubeModel* host = nullptr;
    Part part = Part::Trim;
    std::unique_ptr<FullModel> full; // none: drawn as it is
};

struct Helmet {
    const CGuiFrame* frame = nullptr;
    bool whole = false; // the brow and the cheeks are the helmet's
    bool drawing = false;
    std::vector<Entry> entries;
    std::vector<std::pair<std::unique_ptr<FullModel>, int>> retired; // with the draws left
};

// Never destroyed: the graphics are gone by the time a process ends.
Helmet& State() {
    static Helmet* const state = new Helmet;
    return *state;
}

void Retire(Helmet& state) {
    for (Entry& entry : state.entries) {
        if (entry.full) state.retired.emplace_back(std::move(entry.full), kDrawsBeforeFree);
    }
    state.entries.clear();
    state.frame = nullptr;
    state.whole = false;
}

// The widget's own model on its first material set, kept in this frame's list with its textures.
const CCubeModel* HostModel(const CGuiModel* widget) {
    const auto& token = widget->GetModel();
    const CModel* const model = token && token->GetObject() != nullptr ? token->GetObject() : nullptr;
    if (model == nullptr) return nullptr;
    model->Touch(0);
    return model->GetCubeModel();
}

// The widgets' longer models, once the frame's own are there.
void Prepare(Helmet& state, const CGuiFrame& frame) {
    if (state.frame == &frame) {
        bool same = true;
        for (const Entry& entry : state.entries) same = same && HostModel(entry.widget) == entry.host;
        if (same) return;
    }
    Retire(state);
    for (const PartName& part : kParts) {
        const CGuiWidget* const widget = frame.FindWidget(part.name);
        if (widget == nullptr || widget->GetWidgetTypeID() != FourCC('MODL')) continue;
        const auto* const model = static_cast<const CGuiModel*>(widget);
        const CCubeModel* const host = HostModel(model);
        if (host == nullptr) { // not loaded yet: at a later draw
            state.entries.clear();
            return;
        }
        state.entries.push_back({model, host, part.part, nullptr});
    }
    state.frame = &frame;

    std::vector<std::optional<Source>> sources;
    std::optional<Shell> cheeks;
    CTransform4f cheeks_place = CTransform4f::Identity();
    for (const Entry& entry : state.entries) {
        sources.push_back(Read(*entry.host));
        if (entry.part == Part::Cheeks && !cheeks && sources.back()) {
            cheeks = HelmetShell::FitShell(sources.back()->mesh, Half::Cheeks);
            cheeks_place = entry.widget->GetWorldTransform();
        }
    }
    bool brow_whole = false, cheeks_whole = false;
    size_t triangles = 0;
    for (size_t i = 0; cheeks && i < state.entries.size(); ++i) {
        Entry& entry = state.entries[i];
        if (!sources[i]) continue;
        const Mesh& mesh = sources[i]->mesh;
        Mesh longer;
        if (entry.part == Part::Trim) {
            // The same shell, from where this widget stands.
            const CVector3f offset =
                (cheeks_place.GetInverse() * entry.widget->GetWorldTransform()).GetTranslation();
            Shell shell = *cheeks;
            shell.axis_y -= offset.GetY();
            shell.start -= offset.GetZ();
            if (std::fabs(offset.GetX()) > 0.01f) continue;
            HelmetShell::ExtendTrim(mesh, shell, longer);
            if (longer.size() == mesh.size()) continue;
        } else {
            const Half half = entry.part == Part::Brow ? Half::Brow : Half::Cheeks;
            const std::optional<Shell> shell = HelmetShell::FitShell(mesh, half);
            if (!shell || !HelmetShell::Extend(mesh, *shell, half, longer)) continue;
        }
        entry.full = Build(*entry.host, *sources[i], longer);
        if (!entry.full) continue;
        triangles += longer.size();
        (entry.part == Part::Brow ? brow_whole : cheeks_whole) |= entry.part != Part::Trim;
    }
    state.whole = brow_whole && cheeks_whole;
    if (state.whole) {
        PortLog::Write("[vr-helmet] full helmet view ready: %u triangles\n", static_cast<unsigned>(triangles));
    } else {
        PortLog::Write("[vr-helmet] this helmet's models can't be carried on (brow %d, cheeks %d): drawn as they are\n",
                       brow_whole, cheeks_whole);
    }
}

} // namespace

bool VrHelmetFull() noexcept {
    const PortVrSettings settings = GetVrSettings();
    return VrImmersive() && settings.visor_helmet_enabled;
}

VrHelmetDrawScope::VrHelmetDrawScope(const CGuiFrame* frame) noexcept {
    Helmet& state = State();
    for (size_t i = 0; i < state.retired.size();) {
        if (--state.retired[i].second > 0) {
            ++i;
        } else {
            state.retired.erase(state.retired.begin() + static_cast<ptrdiff_t>(i));
        }
    }
    if (frame != nullptr && VrHelmetFull()) {
        Prepare(state, *frame);
        state.drawing = state.whole;
    }
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_HELMET);
}

VrHelmetDrawScope::~VrHelmetDrawScope() {
    State().drawing = false;
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
}

bool VrHelmetDrawModel(const CGuiModel* widget, const CModelFlags& flags) noexcept {
    const Helmet& state = State();
    if (!state.drawing) return false;
    for (const Entry& entry : state.entries) {
        if (entry.widget == widget && entry.full) {
            // As CModel::Draw does. The textures are the host's to load.
            CCubeMaterial::ResetCachedMaterials();
            if (HostModel(widget)->TryLockTextures()) entry.full->model->Draw(flags);
            return true;
        }
    }
    return false;
}

void VrHelmetForgetModel(const CGuiModel* widget) noexcept {
    Helmet& state = State();
    for (const Entry& entry : state.entries) {
        if (entry.widget == widget) {
            Retire(state);
            return;
        }
    }
}

} // namespace PortVr
