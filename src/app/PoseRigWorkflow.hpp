#pragma once

#include "core/Document.hpp"

#include <functional>

class QWidget;

namespace sculptforge {

bool openPoseRigWorkflow(QWidget* parent, Document& document,
                         const std::function<void()>& syncViewport);

}  // namespace sculptforge
