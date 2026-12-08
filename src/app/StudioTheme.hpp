#pragma once

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QString>
#include <QStyleFactory>

namespace sculptforge {

// Anti-slop dark studio palette (Archetype A/B hybrid tailored for 3D sculpting):
// Deep monochrome surfaces, 1px hairline borders, restrained cobalt accent, zero decorative clutter.
inline void applyStudioTheme(QApplication& app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QFont uiFont(QStringLiteral("Segoe UI"), 9);
    uiFont.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(uiFont);

    QPalette p;
    p.setColor(QPalette::Window, QColor(0x0F, 0x10, 0x13));
    p.setColor(QPalette::WindowText, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Base, QColor(0x14, 0x16, 0x1A));
    p.setColor(QPalette::AlternateBase, QColor(0x18, 0x1A, 0x20));
    p.setColor(QPalette::ToolTipBase, QColor(0x18, 0x1A, 0x20));
    p.setColor(QPalette::ToolTipText, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Text, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Button, QColor(0x18, 0x1B, 0x21));
    p.setColor(QPalette::ButtonText, QColor(0xE4, 0xE6, 0xEB));
    p.setColor(QPalette::BrightText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::Highlight, QColor(0x3B, 0x82, 0xF6));
    p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::PlaceholderText, QColor(0x71, 0x76, 0x82));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x5E, 0x63, 0x6E));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x5E, 0x63, 0x6E));
    app.setPalette(p);

    app.setStyleSheet(QStringLiteral(R"(
        QMainWindow {
            background-color: #0f1013;
        }
        QMenuBar {
            background-color: #121418;
            color: #d4d7de;
            border-bottom: 1px solid #22252c;
            padding: 2px 6px;
            spacing: 4px;
        }
        QMenuBar::item {
            background: transparent;
            padding: 4px 10px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: #1f232b;
            color: #f4f5f7;
        }
        QMenu {
            background-color: #16181e;
            color: #e4e6eb;
            border: 1px solid #2a2e37;
            padding: 4px;
        }
        QMenu::item {
            padding: 5px 24px 5px 12px;
            border-radius: 4px;
        }
        QMenu::item:selected {
            background-color: #2563eb;
            color: #ffffff;
        }
        QMenu::separator {
            height: 1px;
            background: #262932;
            margin: 4px 8px;
        }
        QToolBar {
            background-color: #121418;
            border-bottom: 1px solid #22252c;
            spacing: 4px;
            padding: 4px 8px;
        }
        QToolButton {
            background-color: transparent;
            color: #d4d7de;
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 4px 10px;
            font-weight: 500;
        }
        QToolButton:hover {
            background-color: #1c1f26;
            border-color: #2c303a;
            color: #f4f5f7;
        }
        QToolButton:pressed {
            background-color: #15171d;
        }
        QToolButton:checked {
            background-color: #1d3258;
            border-color: #3b82f6;
            color: #ffffff;
        }
        QToolButton:disabled {
            color: #555a66;
        }
        QDockWidget {
            color: #d4d7de;
            font-weight: 600;
            titlebar-close-icon: none;
            titlebar-normal-icon: none;
        }
        QDockWidget::title {
            background-color: #121418;
            border-bottom: 1px solid #22252c;
            padding: 8px 12px;
            text-align: left;
        }
        QWidget#BrushPanel, QWidget#InspectorPanel {
            background-color: #121418;
            border-right: 1px solid #22252c;
        }
        QWidget#InspectorPanel {
            border-right: none;
            border-left: 1px solid #22252c;
        }
        QListWidget {
            background-color: #14161b;
            color: #e4e6eb;
            border: 1px solid #242832;
            border-radius: 5px;
            padding: 3px;
            outline: none;
        }
        QListWidget::item {
            padding: 5px 8px;
            border-radius: 4px;
        }
        QListWidget::item:hover {
            background-color: #1d212a;
        }
        QListWidget::item:selected {
            background-color: #1d3258;
            color: #ffffff;
        }
        QComboBox {
            background-color: #14161b;
            color: #e4e6eb;
            border: 1px solid #262a34;
            border-radius: 5px;
            padding: 4px 8px;
        }
        QComboBox:hover {
            border-color: #3b4150;
        }
        QComboBox QAbstractItemView {
            background-color: #16181e;
            color: #e4e6eb;
            border: 1px solid #2a2e37;
            selection-background-color: #2563eb;
        }
        QTabWidget::pane {
            border: none;
            background-color: #121418;
        }
        QTabBar::tab {
            background-color: #121418;
            color: #8b919e;
            border: none;
            border-bottom: 2px solid transparent;
            padding: 6px 14px;
            font-weight: 600;
        }
        QTabBar::tab:hover {
            color: #e4e6eb;
        }
        QTabBar::tab:selected {
            color: #ffffff;
            border-bottom-color: #3b82f6;
        }
        QDoubleSpinBox {
            background-color: #14161b;
            color: #e4e6eb;
            border: 1px solid #262a34;
            border-radius: 4px;
            padding: 3px 5px;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 11px;
        }
        QDoubleSpinBox:focus {
            border-color: #3b82f6;
        }
        QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
            width: 14px;
            background: #1b1f27;
            border-left: 1px solid #262a34;
        }
        QLabel#SectionLabel {
            color: #8b919e;
            font-size: 11px;
            font-weight: 600;
            padding-top: 6px;
        }
        QLabel#ValueReadout {
            color: #e4e6eb;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 11px;
        }
        QPushButton {
            background-color: #1a1d24;
            color: #e4e6eb;
            border: 1px solid #2b2f3a;
            border-radius: 5px;
            padding: 6px 10px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #222630;
            border-color: #3b4150;
        }
        QPushButton:pressed {
            background-color: #16181f;
        }
        QPushButton:checked {
            background-color: #2563eb;
            border-color: #3b82f6;
            color: #ffffff;
        }
        QPushButton:focus {
            border-color: #60a5fa;
        }
        QCheckBox {
            color: #d4d7de;
            spacing: 8px;
        }
        QCheckBox::indicator {
            width: 15px;
            height: 15px;
            border-radius: 3px;
            border: 1px solid #353a47;
            background-color: #16181f;
        }
        QCheckBox::indicator:hover {
            border-color: #4f576b;
        }
        QCheckBox::indicator:checked {
            background-color: #2563eb;
            border-color: #3b82f6;
        }
        QSlider::groove:horizontal {
            height: 4px;
            background: #252932;
            border-radius: 2px;
        }
        QSlider::sub-page:horizontal {
            background: #3b82f6;
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            background: #f4f5f7;
            border: 1px solid #16181f;
            width: 12px;
            height: 12px;
            margin: -4px 0;
            border-radius: 6px;
        }
        QSlider::handle:horizontal:hover {
            background: #ffffff;
            border-color: #3b82f6;
        }
        QStatusBar {
            background-color: #101216;
            color: #8b919e;
            border-top: 1px solid #22252c;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 11px;
        }
        QStatusBar::item {
            border: none;
        }
    )"));
}

}  // namespace sculptforge
