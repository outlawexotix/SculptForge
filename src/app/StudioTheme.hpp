#pragma once

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QString>
#include <QStyleFactory>

namespace sculptforge {

inline void applyStudioTheme(QApplication& app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QFont uiFont(QStringLiteral("Segoe UI"), 9);
    uiFont.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(uiFont);

    QPalette p;
    p.setColor(QPalette::Window, QColor(0x09, 0x17, 0x20));
    p.setColor(QPalette::WindowText, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Base, QColor(0x14, 0x16, 0x1A));
    p.setColor(QPalette::AlternateBase, QColor(0x18, 0x1A, 0x20));
    p.setColor(QPalette::ToolTipBase, QColor(0x18, 0x1A, 0x20));
    p.setColor(QPalette::ToolTipText, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Text, QColor(0xEC, 0xEE, 0xF2));
    p.setColor(QPalette::Button, QColor(0x18, 0x1B, 0x21));
    p.setColor(QPalette::ButtonText, QColor(0xE4, 0xE6, 0xEB));
    p.setColor(QPalette::BrightText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::Highlight, QColor(0x16, 0x69, 0x76));
    p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::PlaceholderText, QColor(0x71, 0x76, 0x82));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x5E, 0x63, 0x6E));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x5E, 0x63, 0x6E));
    app.setPalette(p);

    app.setStyleSheet(QStringLiteral(R"(
        QMainWindow { background-color: #08131c; }
        QWidget#HologramWorkspace {
            background: qradialgradient(cx:0.82, cy:0.16, radius:0.94,
                                        stop:0 #1b4856, stop:0.5 #132e3a, stop:1 #08131d);
        }
        QLabel#WorkspaceBrand {
            color: #d8f9f7;
            font-size: 17px;
            font-weight: 700;
            padding: 0 10px;
        }
        QWidget#ControlSurface, QToolBar#CanvasCommands {
            background: qlineargradient(x1:0,y1:0,x2:0,y2:1,
                                        stop:0 rgba(33,75,88,145), stop:1 rgba(5,20,32,188));
            border: 1px solid rgba(114,222,222,100);
            border-top-color: rgba(143,242,231,157);
            border-radius: 8px;
        }
        QSplitter::handle:horizontal {
            margin: 20px 3px;
            background: rgba(114,222,222,44);
            border-radius: 1px;
        }
        QSplitter::handle:horizontal:hover { background: #8beadd; }
        QMenuBar {
            background-color: #0d202a;
            color: #d4d7de;
            border-bottom: 1px solid #244551;
            padding: 2px 6px;
            spacing: 4px;
        }
        QMenuBar::item {
            background: transparent;
            padding: 4px 10px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: #173c4a;
            color: #f4f5f7;
        }
        QMenu {
            background-color: rgba(8,27,39,225);
            color: #e2f6f6;
            border: 1px solid #428392;
            border-radius: 8px;
            padding: 6px;
        }
        QMenu::item {
            padding: 5px 24px 5px 12px;
            border-radius: 4px;
        }
        QMenu::item:selected {
            background-color: #1a6572;
            color: #ffffff;
        }
        QMenu::separator {
            height: 1px;
            background: #262932;
            margin: 4px 8px;
        }
        QToolBar {
            background-color: rgba(8, 22, 32, 206);
            border: 1px solid rgba(113, 226, 218, 105);
            border-radius: 8px;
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
            background-color: #173c4a;
            border-color: #2c303a;
            color: #f4f5f7;
        }
        QToolButton:pressed {
            background-color: #15171d;
        }
        QToolButton:checked {
            background-color: #194857;
            border-color: #53c7c5;
            color: #ffffff;
        }
        QToolButton:disabled {
            color: #555a66;
        }
        QTabWidget#WorkspacePages QScrollArea,
        QTabWidget#WorkspacePages QScrollArea > QWidget,
        QWidget#BrushPanel, QWidget#InspectorPanel { background: transparent; }
        QToolButton:focus, QComboBox:focus, QLineEdit:focus {
            border: 1px solid #84e9e0;
        }
        QListWidget {
            background-color: #102631;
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
            background-color: #194857;
            color: #ffffff;
        }
        QComboBox {
            background-color: #102631;
            color: #e4e6eb;
            border: 1px solid #315464;
            border-radius: 5px;
            padding: 4px 8px;
        }
        QComboBox:hover {
            border-color: #477885;
        }
        QComboBox QAbstractItemView {
            background-color: #102631;
            color: #e4e6eb;
            border: 1px solid #2a2e37;
            selection-background-color: #1a6572;
        }
        QTabWidget#WorkspacePages::pane {
            border: 1px solid rgba(114,222,222,100);
            border-radius: 7px;
            background: qlineargradient(x1:0,y1:0,x2:1,y2:1,
                                        stop:0 rgba(22,58,72,148), stop:1 rgba(7,22,33,206));
        }
        QTabBar::tab {
            background-color: rgba(9,28,41,190);
            color: #8b919e;
            border: none;
            border-bottom: 2px solid transparent;
            padding: 8px 12px;
            font-weight: 600;
        }
        QTabBar::tab:hover {
            color: #e4e6eb;
        }
        QTabBar::tab:selected {
            color: #d8fffa;
            background-color: rgba(26,92,105,182);
            border-bottom-color: #78eddb;
        }
        QDoubleSpinBox {
            background-color: #102631;
            color: #e4e6eb;
            border: 1px solid #315464;
            border-radius: 4px;
            padding: 3px 5px;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 11px;
        }
        QDoubleSpinBox:focus {
            border-color: #53c7c5;
        }
        QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
            width: 14px;
            background: #1b1f27;
            border-left: 1px solid #315464;
        }
        QLabel#SectionLabel {
            color: #a7c9d0;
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
            background-color: rgba(9,31,44,195);
            color: #e4e6eb;
            border: 1px solid #315464;
            border-radius: 5px;
            padding: 6px 10px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #19404e;
            border-color: #477885;
        }
        QPushButton:pressed {
            background-color: #16181f;
        }
        QPushButton:checked {
            background-color: #1a6572;
            border-color: #53c7c5;
            color: #ffffff;
        }
        QPushButton:focus {
            border-color: #87f1e0;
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
            background-color: #1a6572;
            border-color: #53c7c5;
        }
        QSlider::groove:horizontal {
            height: 4px;
            background: #252932;
            border-radius: 2px;
        }
        QSlider::sub-page:horizontal {
            background: #4cbebc;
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
            border-color: #53c7c5;
        }
        QStatusBar {
            background-color: #0d202a;
            color: #8b919e;
            border-top: 1px solid #244551;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 11px;
        }
        QStatusBar::item {
            border: none;
        }
    )"));
}

}  // namespace sculptforge
