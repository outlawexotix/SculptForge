#include "core/CommandRegistry.hpp"
#include "core/FiberGen.hpp"
#include "core/PoseRig.hpp"
#include "core/Primitives.hpp"

#include <algorithm>
#include <array>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

std::vector<RenderPreset> builtInRenderPresets() {
    std::vector<RenderPreset> presets;

    {
        RenderPreset p;
        p.name = "Studio Clay";
        p.material = MaterialSettings::fromPreset(MaterialPreset::SculptorClay);
        p.lighting = LightingSettings{};
        presets.push_back(p);
    }
    {
        RenderPreset p;
        p.name = "Warm Wax";
        p.material = MaterialSettings::fromPreset(MaterialPreset::MatteWax);
        p.lighting.keyAzimuthDeg = 35.0f;
        p.lighting.keyElevationDeg = 40.0f;
        p.lighting.keyIntensity = 0.90f;
        p.lighting.rimIntensity = 0.35f;
        p.lighting.clearColor = {0.09f, 0.085f, 0.085f};
        presets.push_back(p);
    }
    {
        RenderPreset p;
        p.name = "Metallic Rim";
        p.material = MaterialSettings::fromPreset(MaterialPreset::BrushedMetal);
        p.lighting.keyAzimuthDeg = 60.0f;
        p.lighting.keyElevationDeg = 55.0f;
        p.lighting.keyIntensity = 1.05f;
        p.lighting.rimIntensity = 0.55f;
        p.lighting.ambientIntensity = 0.75f;
        p.lighting.clearColor = {0.055f, 0.062f, 0.078f};
        presets.push_back(p);
    }
    {
        RenderPreset p;
        p.name = "Ceramic Product";
        p.material = MaterialSettings::fromPreset(MaterialPreset::CeramicGloss);
        p.lighting.keyAzimuthDeg = 28.0f;
        p.lighting.keyElevationDeg = 52.0f;
        p.lighting.keyIntensity = 0.95f;
        p.lighting.fillIntensity = 0.42f;
        p.lighting.ambientIntensity = 1.15f;
        p.lighting.clearColor = {0.11f, 0.12f, 0.135f};
        presets.push_back(p);
    }
    {
        RenderPreset p;
        p.name = "Dramatic Silhouette";
        p.material = MaterialSettings::fromPreset(MaterialPreset::Chalk);
        p.lighting.keyAzimuthDeg = 125.0f;
        p.lighting.keyElevationDeg = 25.0f;
        p.lighting.keyIntensity = 1.15f;
        p.lighting.fillIntensity = 0.08f;
        p.lighting.rimIntensity = 0.65f;
        p.lighting.ambientIntensity = 0.45f;
        p.lighting.clearColor = {0.04f, 0.043f, 0.052f};
        presets.push_back(p);
    }

    return presets;
}

CommandEngine::CommandEngine(Document& document, MaterialSettings& material, LightingSettings& lighting)
    : m_document(document),
      m_material(material),
      m_lighting(lighting) {}

std::string CommandEngine::helpText() const {
    return "Commands:\n"
           "  new_sphere [subdiv]\n"
           "  add_primitive <box|cylinder|torus|cone|capsule>\n"
           "  stamp_pattern [count_1_to_512]\n"
           "  subdivide\n"
           "  remesh <resolution>\n"
           "  decimate <ratio_0.1_to_0.9>\n"
           "  unwrap_uvs\n"
           "  clear_mask | invert_mask | blur_mask\n"
           "  add_layer [name] | bake_layers\n"
           "  set_transform <px> <py> <pz> <rx> <ry> <rz> <sx> <sy> <sz>\n"
           "  pose_rotate <ax> <ay> <az> <degrees>\n"
           "  generate_fibers [count] [length]\n"
           "  set_preset <clay|wax|metal|ceramic|silhouette>\n"
           "  undo | redo | help";
}

CommandResult CommandEngine::executeLine(const std::string& commandLine) {
    std::string line = commandLine;
    if (const std::size_t hashPos = line.find('#'); hashPos != std::string::npos) {
        line.erase(hashPos);
    }
    std::istringstream iss(line);
    std::string cmd;
    if (!(iss >> cmd)) {
        return CommandResult{true, {}, false, false};
    }

    if (cmd == "help") {
        return CommandResult{true, helpText(), false, false};
    }
    if (cmd == "new_sphere") {
        std::uint32_t subdiv = 16;
        iss >> subdiv;
        m_document.replaceMesh(makeSubdividedSphere(1.0f, subdiv), "Sphere");
        return CommandResult{true, "Created new sphere.", true, false};
    }
    if (cmd == "add_primitive") {
        std::string kind;
        if (!(iss >> kind)) {
            return CommandResult{false, "Usage: add_primitive <box|cylinder|torus|cone|capsule>", false, false};
        }
        if (kind == "box") m_document.addSubTool(makeBox(), "Box", true);
        else if (kind == "cylinder") m_document.addSubTool(makeCylinder(), "Cylinder", true);
        else if (kind == "torus") m_document.addSubTool(makeTorus(), "Torus", true);
        else if (kind == "cone") m_document.addSubTool(makeCone(), "Cone", true);
        else if (kind == "capsule") m_document.addSubTool(makeCapsule(), "Capsule", true);
        else return CommandResult{false, "Unknown primitive: " + kind, false, false};
        return CommandResult{true, "Added primitive " + kind + ".", true, false};
    }
    if (cmd == "stamp_pattern") {
        std::uint32_t count = 12;
        if (!(iss >> count) || count == 0 || count > 512) {
            return CommandResult{false, "Usage: stamp_pattern [count_1_to_512]", false, false};
        }
        const auto& bounds = m_document.mesh().bounds;
        if (!bounds.valid) {
            return CommandResult{false, "The active subtool has no usable bounds.", false, false};
        }
        const float centerZ = (bounds.min.z + bounds.max.z) * 0.5f;
        const float centerY = (bounds.min.y + bounds.max.y) * 0.5f;
        const float span = std::max(0.25f, bounds.max.x - bounds.min.x);
        const std::array path{
            Vec3{bounds.min.x + span * 0.12f, centerY, centerZ},
            Vec3{bounds.min.x + span * 0.36f, centerY + span * 0.16f, centerZ},
            Vec3{bounds.min.x + span * 0.64f, centerY - span * 0.16f, centerZ},
            Vec3{bounds.min.x + span * 0.88f, centerY, centerZ},
        };
        Mesh pattern = makeStampPattern(path, makeBox(0.22f, 0.16f, 0.08f, 1), count,
                                       std::clamp(span / static_cast<float>(count) * 0.34f, 0.025f, 0.16f));
        if (pattern.empty()) {
            return CommandResult{false, "Could not generate the stamp pattern.", false, false};
        }
        m_document.addSubTool(std::move(pattern), "Curve Stamp Pattern", true);
        return CommandResult{true, "Added a repeatable stamp pattern subtool.", true, false};
    }
    if (cmd == "subdivide") {
        const bool ok = m_document.subdivideActiveSubTool(true);
        return CommandResult{ok, ok ? "Subdivided active subtool." : "Subdivision failed or limit reached.", ok, false};
    }
    if (cmd == "remesh") {
        std::uint32_t res = 40;
        iss >> res;
        const bool ok = m_document.remeshActiveSubTool(res, true);
        return CommandResult{ok, ok ? "Remeshed active subtool." : "Remesh failed.", ok, false};
    }
    if (cmd == "decimate") {
        float ratio = 0.5f;
        iss >> ratio;
        const bool ok = m_document.decimateActiveSubTool(ratio, true);
        return CommandResult{ok, ok ? "Decimated active subtool." : "Decimate failed.", ok, false};
    }
    if (cmd == "unwrap_uvs") {
        const bool ok = m_document.unwrapActiveSubToolUvs(true);
        return CommandResult{ok, ok ? "Unwrapped box-atlas UVs." : "UV unwrap failed.", ok, false};
    }
    if (cmd == "clear_mask") {
        const bool ok = m_document.clearActiveMask(true);
        return CommandResult{true, ok ? "Cleared mask." : "Mask already clear.", ok, false};
    }
    if (cmd == "invert_mask") {
        const bool ok = m_document.invertActiveMask(true);
        return CommandResult{ok, "Inverted mask.", ok, false};
    }
    if (cmd == "blur_mask") {
        const bool ok = m_document.blurActiveMask(true);
        return CommandResult{true, ok ? "Blurred mask." : "No mask changes.", ok, false};
    }
    if (cmd == "add_layer") {
        std::string name;
        iss >> name;
        m_document.addLayer(name, true);
        return CommandResult{true, "Added sculpt layer.", true, false};
    }
    if (cmd == "bake_layers") {
        const bool ok = m_document.bakeAllLayers(true);
        return CommandResult{true, ok ? "Baked all layers." : "No layers to bake.", ok, false};
    }
    if (cmd == "set_transform") {
        Transform t;
        if (!(iss >> t.position.x >> t.position.y >> t.position.z >>
              t.rotationDegrees.x >> t.rotationDegrees.y >> t.rotationDegrees.z >>
              t.scale.x >> t.scale.y >> t.scale.z)) {
            return CommandResult{false, "Usage: set_transform px py pz rx ry rz sx sy sz", false, false};
        }
        const bool ok = m_document.setActiveSubToolTransform(t, true);
        return CommandResult{ok, ok ? "Updated transform." : "Transform unchanged or invalid.", ok, false};
    }
    if (cmd == "pose_rotate") {
        Vec3 axis{0.0f, 1.0f, 0.0f};
        float deg = 0.0f;
        if (!(iss >> axis.x >> axis.y >> axis.z >> deg)) {
            return CommandResult{false, "Usage: pose_rotate ax ay az degrees", false, false};
        }
        const Vec3 pivot = m_document.mesh().bounds.center();
        const bool ok = poseRotateUnmasked(m_document, pivot, axis, deg, true);
        return CommandResult{ok, ok ? "Applied pose rotation." : "Pose rotation had no effect.", ok, false};
    }
    if (cmd == "generate_fibers") {
        FiberSettings fs;
        iss >> fs.maxStrands >> fs.length;
        Mesh fibers = generateFibers(m_document.mesh(), fs);
        if (fibers.empty()) {
            return CommandResult{false, "Could not generate fibers (mesh may be fully masked).", false, false};
        }
        m_document.addSubTool(std::move(fibers), "Fibers", true);
        return CommandResult{true, "Generated Fibers subtool.", true, false};
    }
    if (cmd == "set_preset") {
        std::string name;
        iss >> name;
        const auto presets = builtInRenderPresets();
        std::size_t idx = 0;
        if (name == "clay") idx = 0;
        else if (name == "wax") idx = 1;
        else if (name == "metal") idx = 2;
        else if (name == "ceramic") idx = 3;
        else if (name == "silhouette") idx = 4;
        else return CommandResult{false, "Unknown preset: " + name, false, false};
        m_material = presets[idx].material;
        m_lighting = presets[idx].lighting;
        return CommandResult{true, "Applied render preset: " + presets[idx].name, false, true};
    }
    if (cmd == "undo") {
        const bool ok = m_document.history().undo(m_document);
        return CommandResult{ok, ok ? "Undid last action." : "Nothing to undo.", ok, false};
    }
    if (cmd == "redo") {
        const bool ok = m_document.history().redo(m_document);
        return CommandResult{ok, ok ? "Redid action." : "Nothing to redo.", ok, false};
    }

    return CommandResult{false, "Unknown command '" + cmd + "'. Type 'help' for a list.", false, false};
}

CommandResult CommandEngine::executeScript(const std::string& scriptText) {
    std::istringstream iss(scriptText);
    std::string line;
    std::ostringstream log;
    bool anyScene = false;
    bool anyLook = false;
    int lineNum = 0;

    while (std::getline(iss, line)) {
        ++lineNum;
        const CommandResult res = executeLine(line);
        anyScene = anyScene || res.sceneChanged;
        anyLook = anyLook || res.lookChanged;
        if (!res.message.empty()) {
            log << "[" << lineNum << "] " << res.message << "\n";
        }
        if (!res.ok) {
            return CommandResult{false, log.str(), anyScene, anyLook};
        }
    }
    return CommandResult{true, log.str(), anyScene, anyLook};
}

}  // namespace sculptforge
