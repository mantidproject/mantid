// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidQtWidgets/Common/DllOption.h"

#include <QObject>

class QWidget;

namespace MantidQt::API {

/** Stops the mouse wheel from changing the value of combo boxes, spin boxes and sliders in a window,
 * when the user has turned on the "disable input scrolling" option. The wheel scrolls the nearest
 * scrollable area around the input instead, so a long window can still be scrolled.
 *
 * The guard filters application events, so it also covers inputs that are created after it, such as
 * those an algorithm dialog builds once a file or workspace has been chosen. It is owned by, and only
 * acts on, the window passed to its constructor.
 */
class EXPORT_OPT_MANTIDQT_COMMON InputScrollingGuard : public QObject {
public:
  /// ConfigService key: when 1, the mouse wheel scrolls the window rather than changing input values
  static constexpr const char *DISABLE_INPUT_SCROLLING_KEY = "MantidOptions.AlgorithmDialog.DisableInputScrolling";

  explicit InputScrollingGuard(QWidget *window);
  ~InputScrollingGuard() override;

  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  QWidget *m_window;
};

} // namespace MantidQt::API
