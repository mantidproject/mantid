// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidQtWidgets/Common/Batch/CellDelegate.h"
#include "MantidQtWidgets/Common/Batch/CellStandardItem.h"
#include "MantidQtWidgets/Common/Batch/QtStandardItemTreeAdapter.h"
#include "MantidQtWidgets/Common/ColorTheme.h"
#include <QKeyEvent>
#include <QPainter>

namespace MantidQt::MantidWidgets::Batch {

namespace {
// Cell backgrounds lighter than this are treated as light, so they need dark text
constexpr int LIGHT_BACKGROUND_LIGHTNESS = 160;
} // namespace

/**
 * Cells are given fixed colours (a white background and black text by default). On a dark theme:
 * - the default white background is dropped, so the view's own background shows through.
 * - black (or unset) text on a cell with no background is replaced with the theme's text colour.
 * - light text on a light (for example pastel state) background is replaced with black.
 * @param option :: The style option to adjust
 * @param themeTextColour :: The text colour of the current theme
 */
void adaptCellColoursForDarkMode(QStyleOptionViewItem &option, QColor const &themeTextColour) {
  if (option.backgroundBrush.style() != Qt::NoBrush && option.backgroundBrush.color() == QColor(Qt::white))
    option.backgroundBrush = QBrush(Qt::NoBrush);

  auto const textColour = option.palette.color(QPalette::Text);
  auto const hasBackground = option.backgroundBrush.style() != Qt::NoBrush;
  if (!hasBackground && (!textColour.isValid() || textColour == QColor(Qt::black)))
    option.palette.setColor(QPalette::Text, themeTextColour);
  else if (hasBackground && option.backgroundBrush.color().lightness() > LIGHT_BACKGROUND_LIGHTNESS &&
           textColour.lightness() > LIGHT_BACKGROUND_LIGHTNESS)
    option.palette.setColor(QPalette::Text, Qt::black);
}

CellDelegate::CellDelegate(QObject *parent, QTreeView const &view, FilteredTreeModel const &filteredModel,
                           QStandardItemModel const &mainModel)
    : QStyledItemDelegate(parent), m_view(view), m_filteredModel(filteredModel), m_mainModel(mainModel) {}

void CellDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const {
  QStyledItemDelegate::initStyleOption(option, index);
  if (isDarkMode())
    adaptCellColoursForDarkMode(*option, m_view.palette().color(QPalette::Text));
}

void CellDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
  QStyledItemDelegate::paint(painter, option, index);
  painter->save();

  auto *item = modelItemFromIndex(m_mainModel, fromMainModel(m_filteredModel.mapToSource(index), m_mainModel));
  auto borderColor = getBorderColor(*item);
  auto borderThickness = getBorderThickness(*item);

  auto isCurrentCell = m_view.currentIndex() == index;
  auto pen = ([isCurrentCell, &borderColor, item]() -> QPen {
    if (isCurrentCell & item->isEditable())
      return QPen(defaultLineColour());
    else
      return QPen(borderColor);
  })();
  pen.setWidth(isCurrentCell ? 2 : borderThickness);

  painter->setPen(pen);
  painter->drawRect(option.rect.adjusted(1, 1, -1, -1));
  painter->restore();
}
} // namespace MantidQt::MantidWidgets::Batch
