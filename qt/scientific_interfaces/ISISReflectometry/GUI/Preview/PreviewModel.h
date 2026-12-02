
// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2021 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include "Common/DllConfig.h"
#include "IPreviewModel.h"
#include "MantidAPI/MatrixWorkspace_fwd.h"
#include "MantidAPI/Workspace_fwd.h"
#include "MantidGeometry/IDTypes.h"
#include "ROIType.h"
#include "Reduction/PreviewRow.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace MantidQt::CustomInterfaces::ISISReflectometry {
class IJobManager;

class MANTIDQT_ISISREFLECTOMETRY_DLL PreviewModel final : public IPreviewModel {
public:
  PreviewModel();
  ~PreviewModel() override = default;

  bool loadWorkspaceFromAds(std::string const &workspaceName) override;
  void loadAndPreprocessWorkspaceAsync(std::string const &workspaceName, IJobManager &jobManager) override;
  void sumBanksAsync(IJobManager &jobManager) override;
  void reduceAsync(IJobManager &jobManager) override;

  Mantid::API::Workspace_sptr getLoadedWs() const override;
  Mantid::API::MatrixWorkspace_sptr getSelectedLoadedWs() const override;
  std::optional<ProcessingInstructions> getSelectedBanks() const override;
  Mantid::API::Workspace_sptr getSummedWs() const override;
  Mantid::API::MatrixWorkspace_sptr getSelectedSummedWs() const override;
  std::optional<ProcessingInstructions> getProcessingInstructions(ROIType regionType) const override;
  std::vector<Mantid::API::Workspace_sptr> getReducedWss() const override;
  Mantid::API::MatrixWorkspace_sptr getSelectedReducedWs() const override;
  std::vector<Mantid::API::MatrixWorkspace_sptr> getReducedWorkspaceMembers() const override;
  bool isWorkspaceGroup() const override;
  std::vector<std::string> getGroupMemberDisplayNames() const override;
  std::vector<std::string> const getSliceDisplayNames() override;
  size_t getNumberOfGroupMembers() const override;
  size_t getSelectedGroupMember() const override;
  size_t getSelectedSlice() const override;
  std::optional<double> getDefaultTheta() const override;
  PreviewRow const &getPreviewRow() const override;
  std::optional<Selection> const getSelectedRegion(ROIType regionType) override;

  void setLoadedWs(Mantid::API::Workspace_sptr workspace);
  void setSummedWs(Mantid::API::Workspace_sptr workspace) override;
  void clearReducedWorkspaces() override;
  void setSelectedGroupMember(size_t index) override;
  void setSelectedSlice(size_t index) override;
  void setTheta(double theta) override;
  void setSelectedBanks(std::optional<ProcessingInstructions> selectedBanks) override;
  void setSelectedRegion(ROIType regionType, Selection const &selection) override;

  void exportSummedWsToAds() const override;
  void exportReducedWsToAds() const override;

private:
  std::optional<PreviewRow> m_runDetails;
  size_t m_selectedGroupMember{0};
  size_t m_selectedSlice{0};

  void createRunDetails(std::string const &workspaceName);
  Mantid::API::MatrixWorkspace_sptr getWorkspaceGroupMember(Mantid::API::Workspace_sptr const &workspace) const;

  std::optional<double> getThetaFromLogs(std::string const &logName) const;

  void setProcessingInstructions(ROIType regionType, ProcessingInstructions processingInstructions);
  void setSelectedRegionMembers(ROIType regionType, Selection const &selection);

  std::optional<Selection> m_selectedSignalRegion;
  std::optional<Selection> m_selectedBackgroundRegion;
  std::optional<Selection> m_selectedTransmissionRegion;
};
} // namespace MantidQt::CustomInterfaces::ISISReflectometry
