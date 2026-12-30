// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#include "MantidQtWidgets/Common/InputScrollingGuard.h"
#include "MantidKernel/ConfigService.h"

#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QScrollBar>
#include <QWidget>

namespace {
/// @return true if the mouse wheel would change the value of this widget
bool isScrollableInput(const QObject *object) {
  if (qobject_cast<const QScrollBar *>(object))
    return false;
  return qobject_cast<const QComboBox *>(object) || qobject_cast<const QAbstractSpinBox *>(object) ||
         qobject_cast<const QAbstractSlider *>(object);
}

/// @return the vertical scroll bar of the nearest area around this widget that can scroll, or nullptr if there is none
QScrollBar *enclosingScrollBar(const QWidget *widget) {
  for (auto *ancestor = widget->parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
    if (const auto *area = qobject_cast<const QAbstractScrollArea *>(ancestor)) {
      auto *scrollBar = area->verticalScrollBar();
      if (scrollBar->maximum() > scrollBar->minimum())
        return scrollBar;
    }
  }
  return nullptr;
}
} // namespace

namespace MantidQt::API {

/**
 * @param window :: the window whose inputs are guarded; it takes ownership of the guard
 */
InputScrollingGuard::InputScrollingGuard(QWidget *window) : QObject(window), m_window(window) {
  if (auto *app = QCoreApplication::instance())
    app->installEventFilter(this);
}

InputScrollingGuard::~InputScrollingGuard() {
  if (auto *app = QCoreApplication::instance())
    app->removeEventFilter(this);
}

/**
 * Redirect wheel events aimed at an input in the guarded window to the scroll area around it.
 * @param watched :: the object receiving the event
 * @param event :: the event
 * @return true if the event was handled here and must not reach the input
 */
bool InputScrollingGuard::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() != QEvent::Wheel || !isScrollableInput(watched))
    return false;
  auto const *input = static_cast<QWidget *>(watched);
  if (input->window() != m_window ||
      !Mantid::Kernel::ConfigService::Instance().getValue<bool>(DISABLE_INPUT_SCROLLING_KEY).value_or(false))
    return false;

  if (auto *scrollBar = enclosingScrollBar(input))
    QCoreApplication::sendEvent(scrollBar, event);
  // Accept the event so that Qt does not pass it on to the input's parent widgets.
  event->accept();
  return true;
}

} // namespace MantidQt::API
