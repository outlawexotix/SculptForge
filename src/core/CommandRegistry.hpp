#pragma once

#include "core/Document.hpp"
#include "core/SceneSettings.hpp"

#include <string>
#include <vector>

namespace sculptforge {

struct RenderPreset {
    std::string name;
    MaterialSettings material;
    LightingSettings lighting;
};

[[nodiscard]] std::vector<RenderPreset> builtInRenderPresets();

struct CommandResult {
    bool ok = false;
    std::string message;
    bool sceneChanged = false;
    bool lookChanged = false;
};

// Documented command/script interface over application actions (no unstable internal pointers).
class CommandEngine {
public:
    CommandEngine(Document& document, MaterialSettings& material, LightingSettings& lighting);

    CommandResult executeLine(const std::string& commandLine);
    CommandResult executeScript(const std::string& scriptText);
    [[nodiscard]] std::string helpText() const;

private:
    Document& m_document;
    MaterialSettings& m_material;
    LightingSettings& m_lighting;
};

}  // namespace sculptforge
