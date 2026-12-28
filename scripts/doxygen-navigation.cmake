# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

# Doxygen 1.18 can index a grouped enumerator under its declaring header
# even when the group owns the only definition. Check the actual anchors
# rather than depending on a version number or a particular symbol hash.
function(redirect_enumerators header group)
    if(NOT EXISTS "${PAGES_API_OUTPUT}/${header}" OR NOT EXISTS "${PAGES_API_OUTPUT}/${group}")
        return()
    endif()
    file(READ "${PAGES_API_OUTPUT}/${header}" declarations)
    file(READ "${PAGES_API_OUTPUT}/${group}" definitions)
    string(REGEX MATCHALL "id=\"gga[0-9a-f]+\"" anchors "${definitions}")
    foreach(anchor IN LISTS anchors)
        string(REGEX MATCH "gga[0-9a-f]+" fragment "${anchor}")
        if(NOT declarations MATCHES "(id|name)=\"${fragment}\"")
            string(REPLACE "href=\"${header}#${fragment}\"" "href=\"${group}#${fragment}\""
                crawl "${crawl}")
        endif()
    endforeach()
    set(crawl "${crawl}" PARENT_SCOPE)
endfunction()

if(NOT DEFINED PAGES_API_OUTPUT OR NOT IS_DIRECTORY "${PAGES_API_OUTPUT}" OR IS_SYMLINK "${PAGES_API_OUTPUT}")
    message(FATAL_ERROR "Expected a staged Doxygen directory")
endif()
set(crawl_path "${PAGES_API_OUTPUT}/doxygen_crawl.html")
if(EXISTS "${crawl_path}")
    file(READ "${crawl_path}" crawl)
    set(original_crawl "${crawl}")
    redirect_enumerators(error_8hpp.html group__api__values.html)
    redirect_enumerators(types_8hpp.html group__api__values.html)
    redirect_enumerators(lexer_8hpp.html group__api__sql.html)
    if(NOT crawl STREQUAL original_crawl)
        file(WRITE "${crawl_path}" "${crawl}")
    endif()
endif()

# A single initial can have a jump link but no corresponding section.
set(enum_path "${PAGES_API_OUTPUT}/functions_enum.html")
if(EXISTS "${enum_path}")
    file(READ "${enum_path}" enums)
    if(enums MATCHES "<div class=\"qindex\"><a class=\"qindex\" href=\"#(index_[a-z])\">[A-Z]</a></div>")
        set(jump "${CMAKE_MATCH_0}")
        set(target "${CMAKE_MATCH_1}")
        if(NOT enums MATCHES "(id|name)=\"${target}\"")
            string(REPLACE "<div " "<div id=\"${target}\" " fixed "${jump}")
            string(REPLACE "${jump}" "${fixed}" enums "${enums}")
            file(WRITE "${enum_path}" "${enums}")
        endif()
    endif()
endif()
