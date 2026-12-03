# Mantid Repository : https://github.com/mantidproject/mantid
#
# Copyright &copy; 2018 ISIS Rutherford Appleton Laboratory UKRI,
#   NScD Oak Ridge National Laboratory, European Spallation Source,
#   Institut Laue - Langevin & CSNS, Institute of High Energy Physics, CAS
# SPDX - License - Identifier: GPL - 3.0 +
import unittest
import subprocess
import sys
import textwrap
import testhelpers
from mantid.api import FrameworkManager


class FrameworkManagerTest(unittest.TestCase):
    def test_cpp_startup_can_defer_python_plugins_until_requested(self):
        self._run_fresh_python("""
            import sys
            from mantid.api import AlgorithmFactory, FrameworkManager

            framework = FrameworkManager.Instance(load_python_plugins=False)
            assert "mantid.simpleapi" not in sys.modules
            assert AlgorithmFactory.exists("Rebin")
            assert not AlgorithmFactory.exists("Mean")
            framework.setNumOMPThreads(1)
            assert FrameworkManager.Instance(load_python_plugins=False).getNumOMPThreads() == 1

            assert FrameworkManager.Instance().getNumOMPThreads() == 1
            assert "mantid.simpleapi" in sys.modules
            assert AlgorithmFactory.exists("Mean")
        """)

    def test_default_startup_still_loads_python_plugins(self):
        self._run_fresh_python("""
            import sys
            from mantid.api import AlgorithmFactory, FrameworkManager

            FrameworkManager.Instance()
            assert "mantid.simpleapi" in sys.modules
            assert AlgorithmFactory.exists("Mean")
        """)

    @staticmethod
    def _run_fresh_python(script):
        result = subprocess.run([sys.executable, "-c", textwrap.dedent(script)], capture_output=True, text=True)
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)

    def test_clear_functions_do_not_throw(self):
        # Test they don't throw for now
        testhelpers.assertRaisesNothing(self, FrameworkManager.clear)
        testhelpers.assertRaisesNothing(self, FrameworkManager.clearData)
        testhelpers.assertRaisesNothing(self, FrameworkManager.clearAlgorithms)
        testhelpers.assertRaisesNothing(self, FrameworkManager.clearInstruments)
        testhelpers.assertRaisesNothing(self, FrameworkManager.clearPropertyManagers)


if __name__ == "__main__":
    unittest.main()
