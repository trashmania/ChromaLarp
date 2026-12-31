// SPDX-License-Identifier: GPL-3.0-only
/*
 *  ChromaLarp - Minecraft Launcher
 *  Copyright (C) 2026 ChromaLarp contributors
 */

#pragma once

#include <QTreeView>

/// Tree view for resource lists (mods, resource packs, ...).
/// Uses a compact drag badge instead of Qt's full-row drag pixmap so that
/// drop targets (for example the virtual folder panel) stay visible.
class ResourceTreeView : public QTreeView {
    Q_OBJECT

   public:
    explicit ResourceTreeView(QWidget* parent = nullptr);

   protected:
    void startDrag(Qt::DropActions supportedActions) override;
};
