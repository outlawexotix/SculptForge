#pragma once

#include "core/Document.hpp"
#include "core/SceneSettings.hpp"

#include <functional>

class QWidget;

namespace sculptforge {

bool openUvStudio(QWidget* parent, Document& document);
bool openTopologyWorkbench(QWidget* parent, Document& document, const std::function<void()>& syncViewport);
bool openBranchHistory(QWidget* parent, Document& document);
bool openReviewManager(QWidget* parent, Document& document, const CameraBookmark& camera);

}  // namespace sculptforge
