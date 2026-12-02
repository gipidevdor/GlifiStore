# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# A check has no stamp: every build rechecks source contents, inventory, style and
# tool identity. This target cannot depend on any project executable (no cycle).
add_custom_target(glifistore_format_check ALL
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}" -DMODE=check
        -P "${PROJECT_SOURCE_DIR}/scripts/format.cmake"
    COMMENT "Checking mandatory pinned native formatting"
    VERBATIM)

# Formatting is an explicit source mutation; normal builds only check.
add_custom_target(glifistore_format
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}" -DMODE=write
        -P "${PROJECT_SOURCE_DIR}/scripts/format.cmake"
    COMMENT "Formatting owned native sources with the pinned style"
    VERBATIM)
