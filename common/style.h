#ifndef CHATSTYLE_H
#define CHATSTYLE_H

#include <QString>

// 客户端与服务器共用的界面样式（扁平化 + 青绿主色）
inline QString chatStyleSheet()
{
    return QStringLiteral(R"(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", sans-serif;
    font-size: 13px;
}
QWidget#Root { background: #eef2f6; }
QFrame#Header {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0f766e, stop:0.6 #14b8a6, stop:1 #2dd4bf);
    border: none;
}
QLabel#HeaderTitle { color: #ffffff; font-size: 21px; font-weight: 700; }
QLabel#HeaderSub { color: rgba(255,255,255,0.88); font-size: 12px; }
QLabel#HeaderBadge {
    color: #ffffff; font-size: 12px;
    background: rgba(255,255,255,0.18);
    border: 1px solid rgba(255,255,255,0.35);
    border-radius: 11px; padding: 3px 12px;
}
QFrame#Card { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px; }
QFrame#Banner { background: #fff1f2; border: 1px solid #fecdd3; border-radius: 8px; }
QLabel#BannerText { color: #be123c; font-size: 13px; font-weight: 600; }
QLabel#Muted { color: #94a3b8; font-size: 12px; }
QLabel#SectionTitle { color: #1e293b; font-size: 14px; font-weight: 600; }
QLabel#FieldLabel { color: #475569; font-size: 13px; }
QLineEdit, QSpinBox {
    background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 6px;
    padding: 7px 10px; color: #1e293b; selection-background-color: #99f6e4;
    selection-color: #134e4a;
}
QLineEdit:focus, QSpinBox:focus { border: 1px solid #14b8a6; background: #ffffff; }
QLineEdit:disabled, QSpinBox:disabled { color: #94a3b8; background: #f1f5f9; }
QPushButton#Primary {
    background: #0d9488; color: #ffffff; border: none; border-radius: 6px;
    padding: 9px 20px; font-size: 13px; font-weight: 600;
}
QPushButton#Primary:hover { background: #0f766e; }
QPushButton#Primary:pressed { background: #115e59; }
QPushButton#Primary:disabled { background: #cbd5e1; color: #f8fafc; }
QPushButton#Ghost {
    background: #ffffff; color: #475569; border: 1px solid #cbd5e1;
    border-radius: 6px; padding: 8px 14px;
}
QPushButton#Ghost:hover { border-color: #14b8a6; color: #0f766e; }
QPushButton#Danger {
    background: #fff1f2; color: #be123c; border: 1px solid #fecdd3;
    border-radius: 6px; padding: 8px 16px; font-weight: 600;
}
QPushButton#Danger:hover { background: #ffe4e6; }
QPushButton#Mini {
    background: transparent; color: #94a3b8; border: none;
    padding: 2px 6px; font-size: 14px;
}
QPushButton#Mini:hover { color: #be123c; }
QLabel#PillOn {
    background: #ccfbf1; color: #0f766e; border-radius: 10px;
    padding: 4px 14px; font-size: 12px; font-weight: 600;
}
QLabel#PillOff {
    background: #f1f5f9; color: #64748b; border-radius: 10px;
    padding: 4px 14px; font-size: 12px; font-weight: 600;
}
QLabel#PillLost {
    background: #ffe4e6; color: #be123c; border-radius: 10px;
    padding: 4px 14px; font-size: 12px; font-weight: 600;
}
QTextEdit#Log {
    background: #0f172a; color: #cbd5e1; border: none; border-radius: 8px;
    padding: 8px; font-family: Consolas, "Cascadia Mono", "Courier New", monospace;
    font-size: 12px;
}
QTextBrowser#Chat {
    background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
    padding: 10px; font-size: 14px;
}
QListWidget {
    background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px;
    padding: 4px; outline: none;
}
QListWidget::item { padding: 7px 8px; border-radius: 5px; color: #334155; }
QListWidget::item:hover { background: #f0fdfa; }
QListWidget::item:selected { background: #ccfbf1; color: #0f766e; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #cbd5e1; border-radius: 5px; min-height: 24px; }
QScrollBar::handle:vertical:hover { background: #94a3b8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QSplitter::handle { background: transparent; }
)");
}

#endif // CHATSTYLE_H
