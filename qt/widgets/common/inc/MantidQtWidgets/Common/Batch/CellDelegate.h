// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
/**
See the developer documentation for Batch Widget at
developer.mantidproject.org/BatchWidget/index.html
*/
#pragma once
#include "MantidQtWidgets/Common/Batch/FilteredTreeModel.h"
#include "MantidQtWidgets/Common/DllOption.h"
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTreeView>

namespace MantidQt {
namespace MantidWidgets {
namespace Batch {
/// Adjust the cell colours in a style option so they can be read on a dark theme
EXPORT_OPT_MANTIDQT_COMMON void adaptCellColoursForDarkMode(QStyleOptionViewItem &option,
                                                            QColor const &themeTextColour);

class CellDelegate : public QStyledItemDelegate {
public:
  explicit CellDelegate(QObject *parent, QTreeView const &view, FilteredTreeModel const &filterModel,
                        QStandardItemModel const &mainModel);
  void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

protected:
  void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;

private:
  QTreeView const &m_view;
  FilteredTreeModel const &m_filteredModel;
  QStandardItemModel const &m_mainModel;
};
} // namespace Batch
} // namespace MantidWidgets
} // namespace MantidQt
