// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "GUI/Common/IJobManager.h"
#include "IPreviewModel.h"
#include "MantidAPI/MatrixWorkspace_fwd.h"
#include "MantidAPI/Workspace_fwd.h"
#include "MantidGeometry/IDTypes.h"
#include "ROIType.h"
#include "Reduction/PreviewRow.h"

#include <boost/optional.hpp>
#include <gmock/gmock.h>

#include <string>

using Mantid::API::MatrixWorkspace_sptr;
using Mantid::API::Workspace_sptr;

namespace MantidQt::CustomInterfaces::ISISReflectometry {

class MockPreviewModel : public IPreviewModel {
public:
  MOCK_METHOD(bool, loadWorkspaceFromAds, (std::string const &workspaceName), (override));
  MOCK_METHOD(void, loadAndPreprocessWorkspaceAsync, (std::string const &, IJobManager &), (override));
  MOCK_METHOD(Workspace_sptr, getLoadedWs, (), (const, override));
  MOCK_METHOD(MatrixWorkspace_sptr, getSelectedLoadedWs, (), (const, override));
  MOCK_METHOD(Workspace_sptr, getSummedWs, (), (const, override));
  MOCK_METHOD(MatrixWorkspace_sptr, getSelectedSummedWs, (), (const, override));
  MOCK_METHOD(std::vector<Workspace_sptr>, getReducedWss, (), (const, override));
  MOCK_METHOD(MatrixWorkspace_sptr, getSelectedReducedWs, (), (const, override));
  MOCK_METHOD(std::vector<MatrixWorkspace_sptr>, getReducedWorkspaceMembers, (), (const, override));
  MOCK_METHOD(bool, isWorkspaceGroup, (), (const, override));
  MOCK_METHOD(std::vector<std::string>, getGroupMemberDisplayNames, (), (const, override));
  MOCK_METHOD(std::vector<std::string> const, getSliceDisplayNames, (), (override));
  MOCK_METHOD(size_t, getNumberOfGroupMembers, (), (const, override));
  MOCK_METHOD(size_t, getSelectedGroupMember, (), (const, override));
  MOCK_METHOD(size_t, getSelectedSlice, (), (const, override));
  MOCK_METHOD(std::optional<ProcessingInstructions>, getSelectedBanks, (), (const, override));
  MOCK_METHOD(std::optional<ProcessingInstructions>, getProcessingInstructions, (ROIType), (const, override));
  MOCK_METHOD(std::optional<double>, getDefaultTheta, (), (const, override));
  MOCK_METHOD(PreviewRow const &, getPreviewRow, (), (const, override));
  MOCK_METHOD(std::optional<Selection> const, getSelectedRegion, (ROIType), (override));

  MOCK_METHOD(void, setSummedWs, (Workspace_sptr), (override));
  MOCK_METHOD(void, clearReducedWorkspaces, (), (override));
  MOCK_METHOD(void, setTheta, (double), (override));
  MOCK_METHOD(void, setSelectedBanks, (std::optional<ProcessingInstructions>), (override));
  MOCK_METHOD(void, setSelectedRegion, (ROIType, Selection const &), (override));
  MOCK_METHOD(void, setSelectedGroupMember, (size_t), (override));
  MOCK_METHOD(void, setSelectedSlice, (size_t), (override));

  MOCK_METHOD(void, sumBanksAsync, (IJobManager &), (override));
  MOCK_METHOD(void, reduceAsync, (IJobManager &), (override));
  MOCK_METHOD(void, exportSummedWsToAds, (), (const, override));
  MOCK_METHOD(void, exportReducedWsToAds, (), (const, override));
};
} // namespace MantidQt::CustomInterfaces::ISISReflectometry
