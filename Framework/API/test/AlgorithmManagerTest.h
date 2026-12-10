// Mantid Repository : https://github.com/mantidproject/mantid
//
// Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
//   NScD Oak Ridge National Laboratory, European Spallation Source,
//   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
// SPDX - License - Identifier: GPL - 3.0 +
#pragma once

#include <cxxtest/TestSuite.h>

#include "MantidAPI/Algorithm.h"
#include "MantidAPI/AlgorithmManager.h"
#include "MantidAPI/AnalysisDataService.h"
#include "MantidAPI/WorkspaceGroup.h"
#include "MantidAPI/WorkspaceProperty.h"
#include "MantidFrameworkTestHelpers/FakeObjects.h"
#include "MantidKernel/ConfigService.h"
#include "MantidKernel/MultiThreaded.h"
#include <Poco/ActiveResult.h>
#include <Poco/ActiveThreadPool.h>
#include <Poco/Runnable.h>
#include <Poco/Thread.h>
#include <latch>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace Mantid::API;

class AlgTest : public Algorithm {
public:
  AlgTest() : Algorithm() {}
  ~AlgTest() override = default;
  void init() override {}
  void exec() override {}
  const std::string name() const override { return "AlgTest"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat1"); }
  const std::string summary() const override { return "Test summary"; }
};

class AlgTestFail : public Algorithm {
public:
  AlgTestFail() : Algorithm() {}
  ~AlgTestFail() override = default;
  void init() override {}
  void exec() override {}
  const std::string name() const override { return "AlgTest"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat2"); }
  const std::string summary() const override { return "Test summary"; }
};

class AlgTestPass : public Algorithm {
public:
  AlgTestPass() : Algorithm() {}
  ~AlgTestPass() override = default;
  void init() override {}
  void exec() override {}
  const std::string name() const override { return "AlgTest"; }
  int version() const override { return (2); }
  const std::string category() const override { return ("Cat4"); }
  const std::string summary() const override { return "Test summary"; }
};

class AlgTestSecond : public Algorithm {
public:
  AlgTestSecond() : Algorithm() {}
  ~AlgTestSecond() override = default;
  void init() override {}
  void exec() override {}
  const std::string name() const override { return "AlgTestSecond"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat3"); }
  const std::string summary() const override { return "Test summary"; }
};

/** Algorithm that always says it's running if asked */
class AlgRunsForever : public Algorithm {
private:
  bool isRunningFlag;

public:
  AlgRunsForever() : Algorithm(), isRunningFlag(true) {}
  ~AlgRunsForever() override = default;
  void init() override {}
  void exec() override {}
  const std::string name() const override { return "AlgRunsForever"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat1"); }
  const std::string summary() const override { return "Test summary"; }
  // Override methods so we can manipulate whether it appears to be running
  ExecutionState executionState() const override {
    return isRunningFlag ? ExecutionState::Running : ExecutionState::Finished;
  }
  ResultState resultState() const override { return isRunningFlag ? ResultState::NotFinished : ResultState::Failed; }
  void setIsRunningTo(bool runningFlag) { isRunningFlag = runningFlag; }
  void cancel() override { isRunningFlag = false; }
};

class AlgThrowsInExec : public Algorithm {
public:
  void init() override {}
  void exec() override { throw std::runtime_error("AlgThrowsInExec failed"); }
  const std::string name() const override { return "AlgThrowsInExec"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat1"); }
  const std::string summary() const override { return "Test summary"; }
};

class AlgWithInputWorkspace : public Algorithm {
public:
  void init() override {
    declareProperty(std::make_unique<WorkspaceProperty<>>("InputWorkspace", "", Mantid::Kernel::Direction::Input));
  }
  void exec() override {}
  const std::string name() const override { return "AlgWithInputWorkspace"; }
  int version() const override { return (1); }
  const std::string category() const override { return ("Cat1"); }
  const std::string summary() const override { return "Test summary"; }
};

class BlockingRunnable final : public Poco::Runnable {
public:
  BlockingRunnable(std::latch &started, std::latch &release) : m_started(started), m_release(release) {}

  void run() override {
    m_started.count_down();
    m_release.wait();
  }

private:
  std::latch &m_started;
  std::latch &m_release;
};

DECLARE_ALGORITHM(AlgTest)
DECLARE_ALGORITHM(AlgRunsForever)
DECLARE_ALGORITHM(AlgTestSecond)
DECLARE_ALGORITHM(AlgThrowsInExec)
DECLARE_ALGORITHM(AlgWithInputWorkspace)

class AlgorithmManagerTest : public CxxTest::TestSuite {
public:
  // This pair of boilerplate methods prevent the suite being created statically
  // This means the constructor isn't called when running other tests
  static AlgorithmManagerTest *createSuite() { return new AlgorithmManagerTest(); }
  static void destroySuite(AlgorithmManagerTest *suite) { delete suite; }

  void testVersionFail() {
    const size_t nalgs = AlgorithmFactory::Instance().getKeys().size();
    TS_ASSERT_THROWS(AlgorithmFactory::Instance().subscribe<AlgTestFail>(), const std::runtime_error &);
    // Size should be the same
    TS_ASSERT_EQUALS(AlgorithmFactory::Instance().getKeys().size(), nalgs);
  }

  void testVersionPass() { TS_ASSERT_THROWS_NOTHING(AlgorithmFactory::Instance().subscribe<AlgTestPass>()); }

  void testInstance() {
    TS_ASSERT_THROWS_NOTHING(AlgorithmManager::Instance().create("AlgTest"));
    TS_ASSERT_THROWS(AlgorithmManager::Instance().create("AlgTest", 3), const std::runtime_error &);
    TS_ASSERT_THROWS(AlgorithmManager::Instance().create("aaaaaa"), const std::runtime_error &);
  }

  void testClear() {
    AlgorithmManager::Instance().clear();
    TS_ASSERT_THROWS_NOTHING(AlgorithmManager::Instance().create("AlgTest"));
    TS_ASSERT_THROWS_NOTHING(AlgorithmManager::Instance().create("AlgTestSecond"));
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().size(), 2);
    AlgorithmManager::Instance().clear();
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().size(), 0);
  }

  void testReturnType() {
    AlgorithmManager::Instance().clear();
    IAlgorithm_sptr alg;
    TS_ASSERT_THROWS_NOTHING(alg = AlgorithmManager::Instance().create("AlgTest", 1));
    TS_ASSERT_DIFFERS(dynamic_cast<Algorithm *>(alg.get()), static_cast<Algorithm *>(nullptr));
    TS_ASSERT_THROWS_NOTHING(alg = AlgorithmManager::Instance().create("AlgTestSecond", 1));
    TS_ASSERT_DIFFERS(dynamic_cast<Algorithm *>(alg.get()), static_cast<Algorithm *>(nullptr));
    TS_ASSERT_DIFFERS(dynamic_cast<IAlgorithm *>(alg.get()), static_cast<IAlgorithm *>(nullptr));
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().size(),
                     2); // To check that crea is called on local objects
  }

  void testManagedType() {
    AlgorithmManager::Instance().clear();
    IAlgorithm_sptr Aptr, Bptr;
    Aptr = AlgorithmManager::Instance().create("AlgTest");
    Bptr = AlgorithmManager::Instance().createUnmanaged("AlgTest");
    TS_ASSERT_DIFFERS(Aptr, Bptr);
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().size(), 1);
    TS_ASSERT_DIFFERS(Aptr.get(), static_cast<Algorithm *>(nullptr));
    TS_ASSERT_DIFFERS(Bptr.get(), static_cast<Algorithm *>(nullptr));
  }

  // This will be called back when an algo starts
  void handleAlgorithmStartingNotification(const Poco::AutoPtr<AlgorithmStartingNotification> & /*pNf*/) {
    m_notificationValue = 12345;
  }

  /** When running an algorithm in async mode, the
   * AlgorithmManager needs to send out a notification
   */
  void testStartingNotification() {
    AlgorithmManager::Instance().clear();
    Poco::NObserver<AlgorithmManagerTest, Mantid::API::AlgorithmStartingNotification> my_observer(
        *this, &AlgorithmManagerTest::handleAlgorithmStartingNotification);
    AlgorithmManager::Instance().notificationCenter.addObserver(my_observer);

    IAlgorithm_sptr Aptr, Bptr;
    Aptr = AlgorithmManager::Instance().create("AlgTest", -1);

    m_notificationValue = 0;
    Poco::ActiveResult<bool> resA = Aptr->executeAsync();
    resA.wait();
    TSM_ASSERT_EQUALS("Notification was received.", m_notificationValue, 12345);

    AlgorithmManager::Instance().notificationCenter.removeObserver(my_observer);
  }

  void testExecuteAsyncIsRunningBeforeWorkerStarts() {
    auto &manager = AlgorithmManager::Instance();
    manager.clear();

    auto &threadPool = Poco::ActiveThreadPool::defaultPool();
    threadPool.joinAll();
    const auto capacity = threadPool.capacity();
    std::latch blockersStarted(capacity);
    std::latch releaseBlockers(1);
    std::vector<std::unique_ptr<BlockingRunnable>> blockers;
    blockers.reserve(capacity);
    // create a bunch of threads to make the worst possible state
    for (int i = 0; i < capacity; ++i) {
      blockers.emplace_back(std::make_unique<BlockingRunnable>(blockersStarted, releaseBlockers));
      threadPool.start(*blockers.back());
    }
    blockersStarted.wait();

    auto algorithm = manager.create("AlgTest");
    auto result = algorithm->executeAsync();

    TS_ASSERT(algorithm->isRunning());
    TS_ASSERT_EQUALS(manager.runningInstances().size(), 1);

    releaseBlockers.count_down();
    result.wait();
    threadPool.joinAll();
    TS_ASSERT(!algorithm->isRunning());
    manager.clear();
  }

  void testThreadSafety() {
    PARALLEL_FOR_NO_WSP_CHECK()
    for (int i = 0; i < 5000; i++) {
      AlgorithmManager::Instance().create("AlgTest");
    }
  }

  void testRemovingByIdRemovesCorrectObject() {
    auto &mgr = AlgorithmManager::Instance();
    const size_t initialManagerSize = mgr.size();
    // 2 different ids for same named algorithm
    auto alg1 = mgr.create("AlgTest");
    auto alg2 = mgr.create("AlgTest");
    TS_ASSERT_EQUALS(initialManagerSize + 2, mgr.size());

    TS_ASSERT_THROWS_NOTHING(mgr.removeById(alg1->getAlgorithmID()));
    TS_ASSERT_EQUALS(initialManagerSize + 1, mgr.size());
    // the right one?
    auto foundAlg = mgr.getAlgorithm(alg2->getAlgorithmID());
    TS_ASSERT(foundAlg);
  }

  void test_runningInstancesOf() {
    AlgorithmManager::Instance().clear();
    // Had better return empty at this point
    TS_ASSERT(AlgorithmManager::Instance().runningInstancesOf("AlgTest").empty())
    // Create an algorithm, but don't start it
    AlgorithmManager::Instance().create("AlgTest");
    // Still empty
    TS_ASSERT(AlgorithmManager::Instance().runningInstancesOf("AlgTest").empty())
    // Create the 'runs forever' algorithm
    AlgorithmManager::Instance().create("AlgRunsForever");
    auto runningAlgorithms = AlgorithmManager::Instance().runningInstancesOf("AlgRunsForever");
    TS_ASSERT_EQUALS(runningAlgorithms.size(), 1);
    TS_ASSERT_EQUALS(runningAlgorithms.at(0)->name(), "AlgRunsForever");
    // Create another 'runs forever' algorithm (without proxy) and another
    // 'normal' one
    auto aRunningAlgorithm = AlgorithmManager::Instance().create("AlgRunsForever", 1);
    TS_ASSERT(AlgorithmManager::Instance().runningInstancesOf("AlgTest").empty())
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().runningInstancesOf("AlgRunsForever").size(), 2);
    // 'Stop' one of the running algorithms and check the count drops
    dynamic_cast<AlgRunsForever *>(aRunningAlgorithm.get())->setIsRunningTo(false);
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().runningInstancesOf("AlgRunsForever").size(), 1);
    TS_ASSERT(AlgorithmManager::Instance().runningInstancesOf("AlgTest").empty())
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().size(), 3);
    AlgorithmManager::Instance().cancelAll();
  }

  void test_cancelAll() {
    AlgorithmManager::Instance().clear();
    std::vector<Algorithm_sptr> algs(5);
    for (size_t i = 0; i < 5; i++) {
      // Create without proxy so that I can cast it to an Algorithm and get at
      // getCancel()
      algs[i] = std::dynamic_pointer_cast<Algorithm>(AlgorithmManager::Instance().create("AlgRunsForever", 1));
      TS_ASSERT(!algs[i]->getCancel());
    }

    AlgorithmManager::Instance().cancelAll();
    TS_ASSERT_EQUALS(AlgorithmManager::Instance().runningInstancesOf("AlgRunsForever").size(), 0);
    AlgorithmManager::Instance().clear();
  }

  void test_finished_algorithms_removed_when_managed_algorithm_finishes() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    // create() itself prunes finished algorithms, so create the algorithm to run first
    auto alg = mgr.create("AlgTest");
    auto finished = createFinishedAlgorithm();
    TS_ASSERT_EQUALS(mgr.size(), 2);

    TS_ASSERT(alg->execute());

    // A synchronously executed algorithm is removed as soon as it finishes, along with any other finished ones.
    // The caller's shared_ptr keeps it alive.
    TS_ASSERT_EQUALS(mgr.size(), 0);
    TS_ASSERT(!mgr.getAlgorithm(alg->getAlgorithmID()));
    TS_ASSERT(!mgr.getAlgorithm(finished->getAlgorithmID()));
    TS_ASSERT(alg->isExecuted());
    mgr.clear();
  }

  void test_finished_algorithms_removed_when_managed_algorithm_fails() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    auto alg = mgr.create("AlgThrowsInExec");
    auto finished = createFinishedAlgorithm();
    TS_ASSERT_EQUALS(mgr.size(), 2);

    alg->setRethrows(true);
    TS_ASSERT_THROWS(alg->execute(), const std::runtime_error &);

    TS_ASSERT_EQUALS(mgr.size(), 0);
    TS_ASSERT(!mgr.getAlgorithm(alg->getAlgorithmID()));
    TS_ASSERT(!mgr.getAlgorithm(finished->getAlgorithmID()));
    mgr.clear();
  }

  void test_finished_algorithms_removed_when_ADS_cleared() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    createFinishedAlgorithm();
    TS_ASSERT_EQUALS(mgr.size(), 1);

    AnalysisDataService::Instance().clear();

    TS_ASSERT_EQUALS(mgr.size(), 0);
  }

  void test_finished_algorithms_removed_when_workspace_deleted_from_ADS() {
    auto &mgr = AlgorithmManager::Instance();
    auto &ads = AnalysisDataService::Instance();
    ads.addOrReplace("AlgorithmManagerTest_ws", std::make_shared<WorkspaceTester>());
    mgr.clear();
    createFinishedAlgorithm();
    TS_ASSERT_EQUALS(mgr.size(), 1);

    ads.remove("AlgorithmManagerTest_ws");

    TS_ASSERT_EQUALS(mgr.size(), 0);
  }

  void test_group_execution_removes_algorithm_when_finished() {
    auto &mgr = AlgorithmManager::Instance();
    auto &ads = AnalysisDataService::Instance();
    auto group = std::make_shared<WorkspaceGroup>();
    ads.addOrReplace("AlgorithmManagerTest_group", group);
    for (const std::string member : {"AlgorithmManagerTest_group_1", "AlgorithmManagerTest_group_2"}) {
      ads.addOrReplace(member, std::make_shared<WorkspaceTester>());
      group->add(member);
    }
    mgr.clear();

    auto alg = mgr.create("AlgWithInputWorkspace");
    alg->setPropertyValue("InputWorkspace", "AlgorithmManagerTest_group");
    TS_ASSERT(alg->execute());

    TS_ASSERT_EQUALS(mgr.size(), 0);
    TS_ASSERT(!mgr.getAlgorithm(alg->getAlgorithmID()));
    mgr.clear();
    ads.clear();
  }

  void test_async_algorithm_not_removed_until_async_execution_returns() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    auto alg = mgr.create("AlgTest");

    // FinishedNotification is sent on the asynchronous thread after the execution state is set to Finished
    FinishedObserver observer(*alg);
    alg->addObserver(observer.m_observer);
    auto result = alg->executeAsync();
    result.wait();
    alg->removeObserver(observer.m_observer);

    TS_ASSERT(observer.m_called);
    TS_ASSERT(observer.m_finishedWhenNotified);
    TS_ASSERT(!observer.m_readyForGCWhenNotified);
    TS_ASSERT(observer.m_stillManagedWhenNotified);

    // executeAsyncImpl() has now returned, so the algorithm can be collected
    TS_ASSERT(alg->isReadyForGarbageCollection());
    mgr.removeFinishedAlgorithms();
    TS_ASSERT(!mgr.getAlgorithm(alg->getAlgorithmID()));
    mgr.clear();
  }

  void test_algorithm_ids_are_nonzero_and_unique() {
    auto first = AlgorithmManager::Instance().createUnmanaged("AlgTest");
    auto second = AlgorithmManager::Instance().createUnmanaged("AlgTest");
    TS_ASSERT_DIFFERS(first->getAlgorithmID(), AlgorithmID{0});
    TS_ASSERT_DIFFERS(second->getAlgorithmID(), AlgorithmID{0});
    TS_ASSERT_DIFFERS(first->getAlgorithmID(), second->getAlgorithmID());
  }

  void test_algorithm_id_not_reused_after_algorithm_deleted() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    auto alg = mgr.create("AlgTest");
    const auto oldID = alg->getAlgorithmID();
    mgr.removeById(oldID);
    alg.reset();

    // The allocator will often hand the freed block to the next algorithm of the same type
    auto newAlg = mgr.create("AlgTest");
    TS_ASSERT_DIFFERS(newAlg->getAlgorithmID(), oldID);
    TS_ASSERT(!mgr.getAlgorithm(oldID));
    TS_ASSERT_EQUALS(mgr.getAlgorithm(newAlg->getAlgorithmID()), newAlg);
    mgr.clear();
  }

  void test_running_algorithms_not_removed_when_ADS_cleared() {
    auto &mgr = AlgorithmManager::Instance();
    mgr.clear();
    mgr.create("AlgRunsForever");

    AnalysisDataService::Instance().clear();

    TS_ASSERT_EQUALS(mgr.size(), 1);
    mgr.cancelAll();
    mgr.clear();
  }

  int m_notificationValue;

private:
  /// Records the algorithm's garbage-collection state when it sends FinishedNotification
  struct FinishedObserver {
    explicit FinishedObserver(IAlgorithm &alg) : m_alg(alg), m_observer(*this, &FinishedObserver::handle) {}
    void handle(const Poco::AutoPtr<Algorithm::FinishedNotification> & /*notification*/) {
      m_called = true;
      m_finishedWhenNotified = m_alg.executionState() == ExecutionState::Finished;
      m_readyForGCWhenNotified = m_alg.isReadyForGarbageCollection();
      // Pruning from the asynchronous thread at this point must not remove the algorithm
      AlgorithmManager::Instance().removeFinishedAlgorithms();
      m_stillManagedWhenNotified = static_cast<bool>(AlgorithmManager::Instance().getAlgorithm(m_alg.getAlgorithmID()));
    }
    IAlgorithm &m_alg;
    Poco::NObserver<FinishedObserver, Algorithm::FinishedNotification> m_observer;
    bool m_called{false};
    bool m_finishedWhenNotified{false};
    bool m_readyForGCWhenNotified{true};
    bool m_stillManagedWhenNotified{false};
  };

  /// Creates a managed algorithm that reports as finished and is ready for garbage collection
  IAlgorithm_sptr createFinishedAlgorithm() {
    auto alg = AlgorithmManager::Instance().create("AlgRunsForever");
    std::dynamic_pointer_cast<AlgRunsForever>(alg)->setIsRunningTo(false);
    return alg;
  }
};
