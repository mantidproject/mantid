// ----------------------------------------------------------------------------
// Exceptions
// ----------------------------------------------------------------------------

%Exception std::runtime_error(SIP_Exception) /PyName=RuntimeError/
{
%TypeHeaderCode
#include <stdexcept>
%End
%RaiseCode
    const char *detail = sipExceptionRef.what();

    SIP_BLOCK_THREADS
    PyErr_SetString(PyExc_RuntimeError, detail);
    SIP_UNBLOCK_THREADS
%End
};

%Exception std::invalid_argument(SIP_Exception) /PyName=ValueError/
{
%TypeHeaderCode
#include <stdexcept>
%End
%RaiseCode
    const char *detail = sipExceptionRef.what();

    SIP_BLOCK_THREADS
    PyErr_SetString(PyExc_ValueError, detail);
    SIP_UNBLOCK_THREADS
%End
};

// Marked /Default/ so functions without an explicit exception specifier still convert any
// C++ exception to Python (as BaseCppError). The deprecated throw() specifier is therefore
// only kept where a specific Python type is required - e.g. throw(std::invalid_argument)
// maps to ValueError - because sip v6 offers no non-deprecated way to express that per
// function; such mappings collapse to BaseCppError if the throw() is dropped.
%Exception std::exception(SIP_Exception) /PyName=BaseCppError, Default/
{
%TypeHeaderCode
#include <exception>
#include <stdexcept>
%End
%RaiseCode
    const char *detail = sipExceptionRef.what();

    // The order in which sip tries the handlers depends on its version: sip 6.17.5 tries this one
    // first, and it matches every type above. Pick the Python type here so that the order is irrelevant.
    PyObject *pyType = PyExc_Exception;
    if (dynamic_cast<const std::invalid_argument *>(&sipExceptionRef))
      pyType = PyExc_ValueError;
    else if (dynamic_cast<const std::runtime_error *>(&sipExceptionRef))
      pyType = PyExc_RuntimeError;

    SIP_BLOCK_THREADS
    PyErr_SetString(pyType, detail);
    SIP_UNBLOCK_THREADS
%End
};
