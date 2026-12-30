// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidAPI/Algorithm.h"
#include "MantidKernel/ConfigService.h"
#include "MantidKernel/ListValidator.h"
#include "MantidQtWidgets/Common/GenericDialog.h"
#include "MantidQtWidgets/Common/InputScrollingGuard.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

#include <cxxtest/TestSuite.h>

#include <memory>

using Mantid::Kernel::ConfigService;
using MantidQt::API::InputScrollingGuard;

namespace {

/// An algorithm with enough option (combo box) properties that its dialog must scroll.
class ManyOptionsTestAlgorithm final : public Mantid::API::Algorithm {
public:
  const std::string name() const override { return "ManyOptionsTestAlgorithm"; }
  int version() const override { return 1; }
  const std::string summary() const override { return "Test algorithm with many option properties."; }

protected:
  void init() override {
    const std::vector<std::string> options{"First", "Second", "Third"};
    for (int i = 0; i < 30; ++i) {
      declareProperty("Option" + std::to_string(i), "First",
                      std::make_shared<Mantid::Kernel::StringListValidator>(options), "An option property");
    }
  }

  void exec() override {}
};

/// Exposes the setup that InterfaceManager normally does for a dialog.
class TestableGenericDialog : public MantidQt::API::GenericDialog {
public:
  using MantidQt::API::AlgorithmDialog::setAlgorithm;
};

/// Set a ConfigService value for the life of this object, then restore the previous value.
class ScopedConfigValue {
public:
  ScopedConfigValue(std::string key, const std::string &value)
      : m_key(std::move(key)), m_previous(ConfigService::Instance().getString(m_key)) {
    ConfigService::Instance().setString(m_key, value);
  }
  ~ScopedConfigValue() { ConfigService::Instance().setString(m_key, m_previous); }
  ScopedConfigValue(const ScopedConfigValue &) = delete;
  ScopedConfigValue &operator=(const ScopedConfigValue &) = delete;

private:
  std::string m_key;
  std::string m_previous;
};

/// A window whose scroll area is too short for its inputs, so it has to scroll.
struct ScrollingWindow {
  ScrollingWindow() : window(std::make_unique<QWidget>()) {
    scrollArea = new QScrollArea(window.get());
    auto *contents = new QWidget();
    contentsLayout = new QVBoxLayout(contents);
    for (int i = 0; i < 20; ++i) {
      auto *combo = new QComboBox();
      combo->addItems({"First", "Second", "Third"});
      contentsLayout->addWidget(combo);
      combos.push_back(combo);
    }
    spinBox = new QSpinBox();
    spinBox->setValue(5);
    contentsLayout->addWidget(spinBox);
    slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 100);
    slider->setValue(50);
    contentsLayout->addWidget(slider);
    scrollArea->setWidget(contents);
    scrollArea->setWidgetResizable(true);

    auto *layout = new QVBoxLayout(window.get());
    layout->addWidget(scrollArea);
    window->resize(300, 150);
    window->show();
    QCoreApplication::processEvents();
  }

  QScrollBar *scrollBar() const { return scrollArea->verticalScrollBar(); }

  std::unique_ptr<QWidget> window;
  QScrollArea *scrollArea;
  QVBoxLayout *contentsLayout;
  std::vector<QComboBox *> combos;
  QSpinBox *spinBox;
  QSlider *slider;
};

void sendWheelDown(QWidget *target) {
  const QPointF localPos(target->rect().center());
  QWheelEvent event(localPos, target->mapToGlobal(localPos), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                    Qt::NoScrollPhase, false);
  QCoreApplication::sendEvent(target, &event);
}

bool styleLetsWheelChangeCombo(const QComboBox *combo) {
  // Some styles (e.g. macOS) never let the wheel change a combo box.
  return combo->style()->styleHint(QStyle::SH_ComboBox_AllowWheelScrolling, nullptr, combo);
}

} // namespace

class InputScrollingGuardTest : public CxxTest::TestSuite {
public:
  static InputScrollingGuardTest *createSuite() { return new InputScrollingGuardTest(); }
  static void destroySuite(InputScrollingGuardTest *suite) { delete suite; }

  void test_wheel_over_combo_scrolls_window_when_input_scrolling_disabled() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    ScrollingWindow window;
    new InputScrollingGuard(window.window.get());
    TS_ASSERT(window.scrollBar()->maximum() > 0);
    TS_ASSERT_EQUALS(window.scrollBar()->value(), 0);

    sendWheelDown(window.combos[1]);

    TS_ASSERT_EQUALS(window.combos[1]->currentIndex(), 0);
    TS_ASSERT(window.scrollBar()->value() > 0);
  }

  void test_wheel_does_not_change_spin_box_or_slider_when_input_scrolling_disabled() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    ScrollingWindow window;
    new InputScrollingGuard(window.window.get());

    sendWheelDown(window.spinBox);
    sendWheelDown(window.slider);

    TS_ASSERT_EQUALS(window.spinBox->value(), 5);
    TS_ASSERT_EQUALS(window.slider->value(), 50);
  }

  void test_wheel_over_combo_changes_value_when_input_scrolling_enabled() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "0");
    ScrollingWindow window;
    new InputScrollingGuard(window.window.get());
    if (!styleLetsWheelChangeCombo(window.combos[1]))
      return;

    sendWheelDown(window.combos[1]);

    TS_ASSERT_EQUALS(window.combos[1]->currentIndex(), 1);
  }

  void test_inputs_created_after_the_guard_are_guarded() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    ScrollingWindow window;
    new InputScrollingGuard(window.window.get());

    auto *lateCombo = new QComboBox();
    lateCombo->addItems({"First", "Second", "Third"});
    window.contentsLayout->addWidget(lateCombo);
    QCoreApplication::processEvents();

    sendWheelDown(lateCombo);

    TS_ASSERT_EQUALS(lateCombo->currentIndex(), 0);
  }

  void test_inputs_in_other_windows_are_not_affected() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    ScrollingWindow guarded;
    new InputScrollingGuard(guarded.window.get());
    ScrollingWindow unguarded;
    if (!styleLetsWheelChangeCombo(unguarded.combos[1]))
      return;

    sendWheelDown(unguarded.combos[1]);

    TS_ASSERT_EQUALS(unguarded.combos[1]->currentIndex(), 1);
  }

  void test_wheel_is_blocked_when_there_is_nothing_to_scroll() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    QWidget window;
    auto *combo = new QComboBox(&window);
    combo->addItems({"First", "Second", "Third"});
    new InputScrollingGuard(&window);
    window.show();
    QCoreApplication::processEvents();

    sendWheelDown(combo);

    TS_ASSERT_EQUALS(combo->currentIndex(), 0);
  }

  void test_algorithm_dialog_scrolls_instead_of_changing_inputs_when_input_scrolling_disabled() {
    ScopedConfigValue option(InputScrollingGuard::DISABLE_INPUT_SCROLLING_KEY, "1");
    Mantid::API::IAlgorithm_sptr algorithm = std::make_shared<ManyOptionsTestAlgorithm>();
    algorithm->initialize();
    TestableGenericDialog dialog;
    dialog.setAlgorithm(algorithm);
    dialog.initializeLayout();
    dialog.show();
    dialog.resize(400, 300);
    QCoreApplication::processEvents();

    auto *scrollArea = dialog.findChild<QScrollArea *>();
    TS_ASSERT(scrollArea);
    auto *scrollBar = scrollArea->verticalScrollBar();
    TS_ASSERT(scrollBar->maximum() > 0);
    auto combos = dialog.findChildren<QComboBox *>();
    TS_ASSERT(combos.size() > 1);

    sendWheelDown(combos[1]);

    TS_ASSERT_EQUALS(combos[1]->currentIndex(), 0);
    TS_ASSERT(scrollBar->value() > 0);
  }
};
