# Graphoryta package dependency helper.
# Keeps external SDK dependencies decoupled and provides common package queries.

if(NOT DEFINED GRAPHORYTA_PACKAGE_DIR)
  set(GRAPHORYTA_PACKAGE_DIR "${CMAKE_CURRENT_LIST_DIR}")
endif()

# Core Graphoryta::Core is a self-contained static library without required
# third-party runtime CMake package dependencies. Optional integrations
# (such as Axiontela when enabled) are resolved here without leaking private
# backend headers into the public interface.
