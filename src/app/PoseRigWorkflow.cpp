#include "app/PoseRigWorkflow.hpp"

#include "core/PoseRig.hpp"

#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <array>
#include <functional>
#include <utility>

namespace sculptforge {

bool openPoseRigWorkflow(QWidget* parent, Document& document,
                         const std::function<void()>& syncViewport) {
    QDialog dialog(parent);
    dialog.setWindowTitle(QObject::tr("Articulated Pose Rig"));
    dialog.resize(420, 250);
    auto* layout = new QVBoxLayout(&dialog);
    auto* note = new QLabel(QObject::tr(
        "Choose a body joint and side. Rotation falls off smoothly around the joint, "
        "and painted masks protect the surface from movement."), &dialog);
    note->setWordWrap(true);
    layout->addWidget(note);
    auto* form = new QFormLayout();
    auto* joint = new QComboBox(&dialog);
    const std::array<std::pair<QString, PoseJoint>, 5> joints{{
        {QObject::tr("Shoulder"), PoseJoint::Shoulder},
        {QObject::tr("Elbow"), PoseJoint::Elbow},
        {QObject::tr("Wrist"), PoseJoint::Wrist},
        {QObject::tr("Hip"), PoseJoint::Hip},
        {QObject::tr("Knee"), PoseJoint::Knee},
    }};
    for (const auto& [label, value] : joints) {
        joint->addItem(label, static_cast<int>(value));
    }
    auto* side = new QComboBox(&dialog);
    side->addItem(QObject::tr("Left"), -1);
    side->addItem(QObject::tr("Right"), 1);
    auto* angle = new QDoubleSpinBox(&dialog);
    angle->setRange(-120.0, 120.0);
    angle->setSingleStep(5.0);
    angle->setValue(20.0);
    angle->setSuffix(QObject::tr("°"));
    form->addRow(QObject::tr("Joint"), joint);
    form->addRow(QObject::tr("Side"), side);
    form->addRow(QObject::tr("Rotation"), angle);
    layout->addLayout(form);
    auto* buttons = new QHBoxLayout();
    auto* apply = new QPushButton(QObject::tr("Apply Pose"), &dialog);
    auto* close = new QPushButton(QObject::tr("Close"), &dialog);
    buttons->addStretch(1);
    buttons->addWidget(apply);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    bool changed = false;
    QObject::connect(apply, &QPushButton::clicked, &dialog, [&]() {
        const auto selectedJoint = static_cast<PoseJoint>(joint->currentData().toInt());
        const int selectedSide = side->currentData().toInt();
        const bool applied = poseRotateJoint(document, selectedJoint, selectedSide,
                                             static_cast<float>(angle->value()), true);
        if (applied) {
            changed = true;
            if (syncViewport) syncViewport();
        }
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
    return changed;
}

}  // namespace sculptforge
