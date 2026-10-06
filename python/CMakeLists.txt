# Python helper scripts are part of the vacask Python package (src/vacask).
# They are staged flat into <lib>/python because the simulator adds that
# directory to PYTHONPATH (scripts can do 'from rawfile import rawread').
set(python_source_directory "${CMAKE_CURRENT_SOURCE_DIR}/src/vacask")

set(python_files
    rawfile.py
    vacaskpp.py
    runtest.py
    sg13g2tovc.py
    xschem2vc.py
    sg13g2xschem.tcl
    ts2vc.py
    ng2vc.py
    ng2vclib/__init__.py
    ng2vclib/converter.py
    ng2vclib/dfl.py
    ng2vclib/exc.py
    ng2vclib/generators.py
    ng2vclib/patterns.py
    ng2vclib/m_devices.py
    ng2vclib/m_file.py
    ng2vclib/m_inst_d.py
    ng2vclib/m_inst_n.py
    ng2vclib/m_inst_passive.py
    ng2vclib/m_inst_q.py
    ng2vclib/m_inst_x.py
    ng2vclib/m_masters.py
    ng2vclib/m_params.py
    ng2vclib/m_model.py
    ng2vclib/m_output.py
)

# Prepare directory for staging the python scripts
set(STAGED_PYTHON_DIRECTORY "${STAGED_LIBRARY_DIRECTORY}/python")
file(MAKE_DIRECTORY "${STAGED_PYTHON_DIRECTORY}")

# Copy .py files to staging directory
set(python_source_files "")
set(python_staged_files "")
foreach(item IN ITEMS ${python_files})
    # Get directory name
    get_filename_component(tmpdirectory "${item}" DIRECTORY)
    if (NOT "${tmpdirectory}" STREQUAL "")
        file(MAKE_DIRECTORY "${STAGED_PYTHON_DIRECTORY}/${tmpdirectory}")
    endif()
    add_custom_command(
        OUTPUT "${STAGED_PYTHON_DIRECTORY}/${item}"
        DEPENDS "${python_source_directory}/${item}"
        MAIN_DEPENDENCY "${python_source_directory}/${item}"
        COMMAND ${CMAKE_COMMAND} ARGS -E copy "${python_source_directory}/${item}" "${STAGED_PYTHON_DIRECTORY}/${tmpdirectory}"
        COMMENT "Staging Python file ${item}"
    )
    list(APPEND python_source_files "${python_source_directory}/${item}")
    list(APPEND python_staged_files "${STAGED_PYTHON_DIRECTORY}/${item}")
endforeach()

add_custom_target(
    "stage_scripts" ALL
    SOURCES "${python_source_files}"
    DEPENDS "${python_staged_files}"
)
