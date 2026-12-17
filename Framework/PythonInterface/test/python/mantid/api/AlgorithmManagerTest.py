# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import subprocess
import sys
import unittest
import testhelpers
from mantid.api import AlgorithmManager, Algorithm, AnalysisDataService, FrameworkManagerImpl, IAlgorithm


SHUTDOWN_GIL_REGRESSION_SCRIPT = r"""
import threading

from mantid.api import AlgorithmFactory, AlgorithmManager, PythonAlgorithm


class ShutdownNeedsGILAlgorithm(PythonAlgorithm):
    started = threading.Event()
    cancelled = threading.Event()

    def PyInit(self):
        pass

    def PyExec(self):
        self.started.set()
        self.cancelled.wait()

    def cancel(self):
        self.cancelled.set()


AlgorithmFactory.subscribe(ShutdownNeedsGILAlgorithm)
algorithm = AlgorithmManager.create("ShutdownNeedsGILAlgorithm")
algorithm.initialize()
algorithm.executeAsync()
if not ShutdownNeedsGILAlgorithm.started.wait(timeout=5.0):
    raise RuntimeError("The asynchronous Python algorithm did not start")
AlgorithmManager.shutdown()
"""


class AlgorithmManagerShutdownTest(unittest.TestCase):
    def test_shutdown_releases_the_gil_while_waiting_for_algorithms(self):
        result = subprocess.run(
            [sys.executable, "-c", SHUTDOWN_GIL_REGRESSION_SCRIPT], capture_output=True, text=True, timeout=15, check=False
        )
        self.assertEqual(0, result.returncode, msg=f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}")


class AlgorithmManagerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Load the plugins
        FrameworkManagerImpl.Instance()

    def test_create_default_version(self):
        alg = testhelpers.assertRaisesNothing(self, AlgorithmManager.create, "ConvertUnits")
        # Tests
        self.assertNotEqual(alg, None)
        self.assertEqual(alg.name(), "ConvertUnits")
        self.assertEqual(alg.version(), 1)
        self.assertEqual(alg.category(), "Transforms\\Units")
        self.assertEqual(alg.helpURL(), "")

    def test_create_unknown_alg_throws(self):
        self.assertRaises(RuntimeError, AlgorithmManager.create, "DoesNotExist")

    def test_created_alg_isinstance_of_IAlgorithm(self):
        alg = AlgorithmManager.create("ConvertUnits")
        self.assertTrue(isinstance(alg, IAlgorithm))

    def test_unmanaged_cppalg_isinstance_of_Algorithm(self):
        alg = AlgorithmManager.createUnmanaged("ConvertUnits")
        self.assertTrue(isinstance(alg, Algorithm))

    def test_size_reports_number_of_managed_algorithms(self):
        # no longer deterministically possible to have a correct answer for size
        # if test are run multi threaded
        # just check we got an integer back
        size = AlgorithmManager.size()
        self.assertTrue(isinstance(size, int))

    def test_getAlgorithm_returns_correct_instance(self):
        returned_instance = AlgorithmManager.create("ConvertUnits")
        id = returned_instance.getAlgorithmID()
        mgr_instance = AlgorithmManager.getAlgorithm(id)
        self.assertEqual(id, mgr_instance.getAlgorithmID())

    def test_removeById_removes_correct_instance(self):
        alg = AlgorithmManager.create("ConvertUnits")
        alg2 = AlgorithmManager.create("ConvertUnits")
        AlgorithmManager.removeById(alg.getAlgorithmID())
        self.assertEqual(None, AlgorithmManager.getAlgorithm(alg.getAlgorithmID()))
        self.assertNotEqual(None, AlgorithmManager.getAlgorithm(alg2.getAlgorithmID()))

    def test_getAlgorithm_returns_None_once_algorithm_has_finished(self):
        alg = AlgorithmManager.create("CreateSingleValuedWorkspace")
        alg.setProperty("DataValue", 1.0)
        alg.setProperty("OutputWorkspace", "AlgorithmManagerTest_finished")
        id = alg.getAlgorithmID()
        self.assertNotEqual(None, AlgorithmManager.getAlgorithm(id))

        alg.execute()

        # A finished algorithm is removed from the manager straight away
        self.assertTrue(alg.isExecuted())
        self.assertEqual(None, AlgorithmManager.getAlgorithm(id))
        AnalysisDataService.remove("AlgorithmManagerTest_finished")

    def test_runningInstancesOf_returns_python_list(self):
        algs = AlgorithmManager.runningInstancesOf("ConvertUnits")
        self.assertTrue(isinstance(algs, list))

        import threading

        class AlgThread(threading.Thread):
            def __init__(self):
                threading.Thread.__init__(self)
                self.algorithm = AlgorithmManager.create("Pause")

            def run(self):
                self.algorithm.initialize()
                self.algorithm.setProperty("Duration", -1.0)  # forever
                self.algorithm.execute()

        # end class
        pause_thread = AlgThread()
        try:
            pause_thread.start()
            while not pause_thread.algorithm.isRunning():
                pass
            # should now be running
            algs = AlgorithmManager.runningInstancesOf("Pause")
            self.assertTrue(isinstance(algs, list))
            self.assertEqual(1, len(algs))
        except:
            pause_thread.algorithm.cancel()
            pause_thread.join()
            raise
        finally:
            pause_thread.algorithm.cancel()
            pause_thread.join()

    def test_clear_removes_all_managed_algorithms(self):
        AlgorithmManager.clear()
        new_size = AlgorithmManager.size()
        self.assertEqual(0, new_size)


if __name__ == "__main__":
    unittest.main()
