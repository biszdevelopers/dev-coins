# Keep the package to DCMS artifacts. Fetched Drogon and trantor install rules
# would otherwise contribute headers, static libraries, and CMake files.
foreach(directory include lib)
    file(REMOVE_RECURSE "${CPACK_TEMPORARY_DIRECTORY}/${directory}")
endforeach()

file(GLOB share_entries "${CPACK_TEMPORARY_DIRECTORY}/share/*")
foreach(entry IN LISTS share_entries)
    if(NOT entry MATCHES "/share/dcms$")
        file(REMOVE_RECURSE "${entry}")
    endif()
endforeach()

file(GLOB bin_entries "${CPACK_TEMPORARY_DIRECTORY}/bin/*")
foreach(entry IN LISTS bin_entries)
    get_filename_component(name "${entry}" NAME)
    if(NOT name MATCHES "^dcms-(server|sim)(\\.exe)?$")
        file(REMOVE_RECURSE "${entry}")
    endif()
endforeach()
