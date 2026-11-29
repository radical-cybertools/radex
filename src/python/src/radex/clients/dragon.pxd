from libc.stdint cimport uint64_t
from libc.time cimport timespec
from libcpp.string_view cimport string_view

from radex.clients.core cimport IClient
from radex.utils.exceptions cimport raise_py_error


cdef extern from "radex/dragon.hpp" namespace "radex::drg::ddict":
    cdef cppclass Client(IClient):
        Client() except +raise_py_error
        Client(const char*, const timespec*) except +raise_py_error
        uint64_t manager_of(string_view) nogil except +raise_py_error
