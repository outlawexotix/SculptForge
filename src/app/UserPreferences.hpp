#pragma once

#include "core/Brush.hpp"

#include <QSettings>

namespace sculptforge {

enum class NavigationPreset {
    SculptForge,  // RMB/Alt+LMB Orbit, MMB Pan, Wheel Zoom
    ZBrush,       // RMB/Empty-LMB Orbit, Alt+RMB Pan, Ctrl+RMB Zoom
    Blender,      // MMB Orbit, Shift+MMB Pan, Ctrl+MMB / Wheel Zoom
};

struct UserPreferences {
    NavigationPreset navPreset = NavigationPreset::SculptForge;
    bool pressureStrength = true;
    bool pressureRadius = false;
    float pressureGamma = 1.0f;
    bool tiltAlpha = true;
    bool lazyMouse = false;
    float lazySmoothing = 0.65f;
    EraserMode eraserMode = EraserMode::InvertBrush;
    bool mirrorX = true;

    static UserPreferences load() {
        QSettings s;
        UserPreferences p;
        p.navPreset = static_cast<NavigationPreset>(s.value(QStringLiteral("nav/preset"), 0).toInt());
        p.pressureStrength = s.value(QStringLiteral("stylus/pressureStrength"), true).toBool();
        p.pressureRadius = s.value(QStringLiteral("stylus/pressureRadius"), false).toBool();
        p.pressureGamma = s.value(QStringLiteral("stylus/pressureGamma"), 1.0f).toFloat();
        p.tiltAlpha = s.value(QStringLiteral("stylus/tiltAlpha"), true).toBool();
        p.lazyMouse = s.value(QStringLiteral("stylus/lazyMouse"), false).toBool();
        p.lazySmoothing = s.value(QStringLiteral("stylus/lazySmoothing"), 0.65f).toFloat();
        p.eraserMode = static_cast<EraserMode>(s.value(QStringLiteral("stylus/eraserMode"), 0).toInt());
        p.mirrorX = s.value(QStringLiteral("brush/mirrorX"), true).toBool();
        return p;
    }

    void save() const {
        QSettings s;
        s.setValue(QStringLiteral("nav/preset"), static_cast<int>(navPreset));
        s.setValue(QStringLiteral("stylus/pressureStrength"), pressureStrength);
        s.setValue(QStringLiteral("stylus/pressureRadius"), pressureRadius);
        s.setValue(QStringLiteral("stylus/pressureGamma"), pressureGamma);
        s.setValue(QStringLiteral("stylus/tiltAlpha"), tiltAlpha);
        s.setValue(QStringLiteral("stylus/lazyMouse"), lazyMouse);
        s.setValue(QStringLiteral("stylus/lazySmoothing"), lazySmoothing);
        s.setValue(QStringLiteral("stylus/eraserMode"), static_cast<int>(eraserMode));
        s.setValue(QStringLiteral("brush/mirrorX"), mirrorX);
    }
};

}  // namespace sculptforge
