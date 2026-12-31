// SPDX-License-Identifier: GPL-3.0-only
/*
 *  ChromaLarp - Minecraft Launcher
 *  Copyright (C) 2026 ChromaLarp contributors
 */

#include "ui/widgets/ResourceTreeView.h"

#include <QDrag>
#include <QFontMetrics>
#include <QIcon>
#include <QMimeData>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QStyle>

#include <memory>

ResourceTreeView::ResourceTreeView(QWidget* parent) : QTreeView(parent) {}

void ResourceTreeView::startDrag(Qt::DropActions supportedActions)
{
    if (!model() || !selectionModel()) {
        return;
    }

    // ResourceFolderModel::NameColumn is 1 for all resource lists.
    QModelIndexList rows = selectionModel()->selectedRows(1);
    if (rows.isEmpty()) {
        rows = selectionModel()->selectedRows(0);
    }
    if (rows.isEmpty()) {
        return;
    }

    std::unique_ptr<QMimeData> mimeData(model()->mimeData(rows));
    if (!mimeData) {
        return;
    }
    if (!mimeData->hasFormat(QStringLiteral("application/x-prism-mod-ids"))) {
        // Not a resource list drag; keep Qt's default behavior.
        QTreeView::startDrag(supportedActions);
        return;
    }

    QString label = model()->data(rows.constFirst(), Qt::DisplayRole).toString();
    if (label.isEmpty()) {
        label = QStringLiteral("mod");
    }
    if (rows.size() > 1) {
        label = QStringLiteral("%1  +%2").arg(label).arg(rows.size() - 1);
    }

    const QFontMetrics fm(font());
    const QString elided = fm.elidedText(label, Qt::ElideRight, 100);
    const int iconSize = 14;
    const int height = qMax(24, fm.height() + 8);
    const int width = qBound(76, 7 + iconSize + 6 + fm.horizontalAdvance(elided) + 8, 150);
    const qreal dpr = devicePixelRatioF();

    QPixmap pixmap(QSize(qRound(width * dpr), qRound(height * dpr)));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QColor background = palette().color(QPalette::Base);
    background.setAlpha(220);
    QColor border = palette().color(QPalette::Highlight);
    border.setAlpha(230);
    painter.setPen(QPen(border, 1));
    painter.setBrush(background);
    painter.drawRoundedRect(QRectF(0.5, 0.5, width - 1, height - 1), 6, 6);

    QIcon icon = QIcon::fromTheme(QStringLiteral("loadermods"));
    if (icon.isNull()) {
        icon = style()->standardIcon(QStyle::SP_FileIcon);
    }
    icon.paint(&painter, QRect(7, (height - iconSize) / 2, iconSize, iconSize), Qt::AlignCenter, QIcon::Normal, QIcon::On);

    painter.setPen(palette().color(QPalette::Text));
    painter.setFont(font());
    painter.drawText(QRect(7 + iconSize + 6, 0, width - (7 + iconSize + 6) - 7, height),
                     Qt::AlignVCenter | Qt::AlignLeft, elided);
    painter.end();

    auto* drag = new QDrag(this);
    drag->setMimeData(mimeData.release());
    drag->setPixmap(pixmap);
    // Put the hotspot on the left edge so the badge extends to the right of
    // the cursor; the folder sidebar stays visible while hovering it.
    drag->setHotSpot(QPoint(5, height / 2));
    drag->exec(supportedActions, defaultDropAction());
}
