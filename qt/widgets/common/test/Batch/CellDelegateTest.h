// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2026 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "MantidQtWidgets/Common/Batch/CellDelegate.h"
#include <QStyleOptionViewItem>
#include <cxxtest/TestSuite.h>

using namespace MantidQt::MantidWidgets::Batch;

class CellDelegateTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static CellDelegateTest *createSuite() { return new CellDelegateTest(); }
  static void destroySuite(CellDelegateTest *suite) { delete suite; }

  void testWhiteBackgroundIsDroppedAndBlackTextUsesThemeColour() {
    auto option = makeOption(QColor(Qt::white), QColor(Qt::black));

    adaptCellColoursForDarkMode(option, THEME_TEXT);

    TS_ASSERT_EQUALS(option.backgroundBrush.style(), Qt::NoBrush);
    TS_ASSERT_EQUALS(option.palette.color(QPalette::Text), THEME_TEXT);
  }

  void testUnsetTextColourUsesThemeColour() {
    auto option = makeOption(QColor(Qt::white), QColor());

    adaptCellColoursForDarkMode(option, THEME_TEXT);

    TS_ASSERT_EQUALS(option.palette.color(QPalette::Text), THEME_TEXT);
  }

  void testOutputTextColourIsKeptOnDroppedBackground() {
    auto const outputGrey = QColor("#808080");
    auto option = makeOption(QColor(Qt::white), outputGrey);

    adaptCellColoursForDarkMode(option, THEME_TEXT);

    TS_ASSERT_EQUALS(option.palette.color(QPalette::Text), outputGrey);
  }

  void testLightTextOnPastelBackgroundIsMadeBlack() {
    auto const paleGreen = QColor("#d0f4d0");
    auto option = makeOption(paleGreen, THEME_TEXT);

    adaptCellColoursForDarkMode(option, THEME_TEXT);

    TS_ASSERT_EQUALS(option.backgroundBrush.color(), paleGreen);
    TS_ASSERT_EQUALS(option.palette.color(QPalette::Text), QColor(Qt::black));
  }

  void testBlackTextOnPastelBackgroundIsKept() {
    auto const paleBlue = QColor("#accbff");
    auto option = makeOption(paleBlue, QColor(Qt::black));

    adaptCellColoursForDarkMode(option, THEME_TEXT);

    TS_ASSERT_EQUALS(option.backgroundBrush.color(), paleBlue);
    TS_ASSERT_EQUALS(option.palette.color(QPalette::Text), QColor(Qt::black));
  }

private:
  const QColor THEME_TEXT = QColor(240, 240, 240);

  QStyleOptionViewItem makeOption(QColor const &background, QColor const &text) {
    QStyleOptionViewItem option;
    option.backgroundBrush = QBrush(background);
    option.palette.setColor(QPalette::Text, text);
    return option;
  }
};
