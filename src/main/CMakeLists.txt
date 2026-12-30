#######################################################################################
#
#  Copyright 2025 OVITO GmbH, Germany
#
#  This file is part of OVITO (Open Visualization Tool).
#
#  OVITO is free software; you can redistribute it and/or modify it either under the
#  terms of the GNU General Public License version 3 as published by the Free Software
#  Foundation (the "GPL") or, at your option, under the terms of the MIT License.
#  If you do not alter this notice, a recipient may use your version of this
#  file under either the GPL or the MIT License.
#
#  You should have received a copy of the GPL along with this program in a
#  file LICENSE.GPL.txt.  You should have received a copy of the MIT License along
#  with this program in a file LICENSE.MIT.txt
#
#  This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND,
#  either express or implied. See the GPL or the MIT License for the specific language
#  governing rights and limitations.
#
#######################################################################################

# Find the required Qt modules.
FIND_PACKAGE(Qt6 ${KINK_MINIMUM_REQUIRED_QT_VERSION} COMPONENTS Core Gui REQUIRED)

# Include the resource in the Win32 executable.
IF(WIN32)
    SET(WINDOWS_RESOURCES resources/kink.rc)
ENDIF(WIN32)

IF(CMAKE_BUILD_TYPE STREQUAL "Release")
    # This will create a GUI application on Windows platform.
    SET(KINK_WIN32_EXECUTABLE "WIN32")
ELSE()
    # This will create a console application on Windows platform.
    SET(KINK_WIN32_EXECUTABLE "")
ENDIF()

# Builds the main executable of the application.
IF(NOT EMSCRIPTEN)
    ADD_EXECUTABLE(Kink ${KINK_WIN32_EXECUTABLE} Main.cpp ${WINDOWS_RESOURCES})
ELSE()
    QT_ADD_EXECUTABLE(Kink Main.cpp ${WINDOWS_RESOURCES})
ENDIF()

# The executable depends on the core module, of course.
TARGET_LINK_LIBRARIES(Kink PRIVATE Core)

# The executable depends on the gui module.
TARGET_LINK_LIBRARIES(Kink PRIVATE Gui)
TARGET_LINK_LIBRARIES(Kink PRIVATE
    Qt6::Core
    Qt6::Gui)

# Support SYCL.
KINK_ADD_SYCL_TO_TARGET(Kink)

# Add standard compile and link options to the CMake target.
KINK_ADD_STANDARD_COMPILE_OPTIONS(Kink)

# Place the executable into the right installation directory.
IF(NOT KINK_BUILD_CONDA)
    IF(APPLE)
        SET_TARGET_PROPERTIES(Kink PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${Kink_BINARY_DIR}")
        INSTALL(TARGETS Kink DESTINATION ".")
    ELSEIF(LINUX)
        SET_TARGET_PROPERTIES(Kink PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${Kink_BINARY_DIR}/bin")
        INSTALL(TARGETS Kink DESTINATION "bin/")
    ELSEIF(WIN32)
        SET_TARGET_PROPERTIES(Kink PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${Kink_BINARY_DIR}")
        INSTALL(TARGETS Kink DESTINATION ".")
    ENDIF()
ELSE()
    IF(APPLE OR LINUX)
        SET_TARGET_PROPERTIES(Kink PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${Kink_BINARY_DIR}/bin")
        INSTALL(TARGETS Kink DESTINATION "bin/")
    ELSEIF(WIN32)
        SET_TARGET_PROPERTIES(Kink PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${KINK_BINARY_DIRECTORY}")
        INSTALL(TARGETS Kink DESTINATION "${KINK_RELATIVE_BINARY_DIRECTORY}")
    ENDIF()
ENDIF()

# Set name of executable.
SET_TARGET_PROPERTIES(Kink PROPERTIES OUTPUT_NAME "kink")

# Copy in HTML/JS launch files.
IF(EMSCRIPTEN)
    GET_TARGET_PROPERTY(APPNAME Kink OUTPUT_NAME)
    CONFIGURE_FILE("${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/plugins/platforms/qtloader.js" "${KINK_BINARY_DIRECTORY}/qtloader.js" COPYONLY)
    CONFIGURE_FILE("wasm/wasm_shell.html" "${KINK_BINARY_DIRECTORY}/wasm_shell.html")
    CONFIGURE_FILE("wasm/index.html" "${KINK_BINARY_DIRECTORY}/index.html" COPYONLY)
    CONFIGURE_FILE("../kink/gui/base/resources/mainwin/window_icon_256.png" "${KINK_BINARY_DIRECTORY}/kink_logo.png" COPYONLY)
ENDIF()

# Under Linux, Qt's Xcb platform plugin will dynamically load the DBus Qt module.
# To avoid the dynamic linker pulling the wrong versions of the Qt module from the
# system path, we make the executable preload the module on application startup.
IF(LINUX AND KINK_REDISTRIBUTABLE_PACKAGE)
    FIND_PACKAGE(Qt6 ${KINK_MINIMUM_REQUIRED_QT_VERSION} COMPONENTS DBus REQUIRED)
    TARGET_LINK_LIBRARIES(Kink PRIVATE Qt6::DBus)
ENDIF()

SET_TARGET_PROPERTIES(Kink PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE)
IF(APPLE)
    IF(NOT KINK_BUILD_CONDA)
        SET_TARGET_PROPERTIES(Kink PROPERTIES MACOSX_BUNDLE TRUE)
        SET_TARGET_PROPERTIES(Kink PROPERTIES INSTALL_RPATH "@executable_path/;@executable_path/../Frameworks/;@executable_path/../PlugIns/")
    ELSE()
        SET_TARGET_PROPERTIES(Kink PROPERTIES MACOSX_BUNDLE FALSE)
        SET_TARGET_PROPERTIES(Kink PROPERTIES INSTALL_RPATH "@loader_path/;@loader_path/../${KINK_RELATIVE_PLUGINS_DIRECTORY}/")
    ENDIF()
ELSEIF(LINUX)
    SET_TARGET_PROPERTIES(Kink PROPERTIES INSTALL_RPATH "$ORIGIN/../${KINK_RELATIVE_LIBRARY_DIRECTORY}/:$ORIGIN/../${KINK_RELATIVE_LIBRARY_DIRECTORY}/lib/:$ORIGIN/../${KINK_RELATIVE_PLUGINS_DIRECTORY}/")
ENDIF()

# Build all plugins first before building the main executable.
FOREACH(plugin ${KINK_PLUGIN_LIST})
    IF(BUILD_SHARED_LIBS)
        ADD_DEPENDENCIES(Kink ${plugin})
    ELSE()
        TARGET_LINK_LIBRARIES(Kink PRIVATE ${plugin})
    ENDIF()
ENDFOREACH()

IF(EMSCRIPTEN)
    # Link to missing Qt libraries (the order does matter).
    IF(NOT KINK_DISABLE_THREADING)
        TARGET_LINK_LIBRARIES(Kink PRIVATE "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQml/WorkerScript/libworkerscriptplugin.a") # QtQml.WorkerScript
    ENDIF()
    TARGET_LINK_LIBRARIES(Kink PRIVATE
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQml/libqmlplugin.a"               # QtQml
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQml/Models/libmodelsplugin.a"     # QtQml.Models
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/libqtquick2plugin.a"        # QtQuick
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Controls/libqtquickcontrols2plugin.a" # QtQuick.Controls
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Controls/impl/libqtquickcontrols2implplugin.a" # QtQuick.Controls.impl
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Controls/Basic/libqtquickcontrols2basicstyleplugin.a" # QtQuick.Controls.Basic
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Controls/Universal/libqtquickcontrols2universalstyleplugin.a" # QtQuick.Controls.Universal
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Controls/Universal/impl/libqtquickcontrols2universalstyleimplplugin.a" # QtQuick.Controls.Universal.impl
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Layouts/libqquicklayoutsplugin.a" # QtQuick.Layouts
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Templates/libqtquicktemplates2plugin.a" # QtQuick.Templates
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/QtQuick/Window/libquickwindow.a" # QtQuick.Window
        "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/qml/Qt/labs/qmlmodels/liblabsmodelsplugin.a" # Qt.labs.qmlmodels
#       "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/plugins/iconengines/libqsvgicon.a"      # SVG Icon engine plugin
#       "${QT_TOOLCHAIN_RELOCATABLE_INSTALL_PREFIX}/plugins/imageformats/libqsvg.a"         # SVG image format plugin
    )
    # When built without exception support, Qt6 passes DISABLE_EXCEPTION_CATCHING=1 to the Emscripten linker (see QtWasmHelpers.cmake).
    # However, Kink requires exception support in its own code. The following commands patch the INTERFACE_LINK_OPTIONS property
    # of the Qt platform module to override the linker flag value.
    get_target_property(_opt_old Qt6::Platform INTERFACE_LINK_OPTIONS)
    string(REPLACE "DISABLE_EXCEPTION_CATCHING=1" "DISABLE_EXCEPTION_CATCHING=0" _opt_new "${_opt_old}")
    set_target_properties(Qt6::Platform PROPERTIES INTERFACE_LINK_OPTIONS "${_opt_new}")
ENDIF()

# Install fonts required by 'minimal' platform plugin on Linux
IF(LINUX AND NOT KINK_BUILD_CONDA)
    INSTALL(DIRECTORY "resources/fonts" DESTINATION "${KINK_RELATIVE_SHARE_DIRECTORY}/")
ENDIF()

IF(LINUX AND KINK_REDISTRIBUTABLE_PACKAGE)

    # Create a qt.conf file.
    # This is required to let Qt search for its plugin modules in the program directory.
    FILE(WRITE "${KINK_BINARY_DIRECTORY}/qt.conf" "[Paths]\nPlugins = ../${KINK_RELATIVE_LIBRARY_DIRECTORY}/plugins_qt/")
    INSTALL(CODE "
        FILE(WRITE \"\${CMAKE_INSTALL_PREFIX}/${KINK_RELATIVE_BINARY_DIRECTORY}/qt.conf\" \"[Paths]\\nPlugins = ../${KINK_RELATIVE_LIBRARY_DIRECTORY}/plugins_qt/\")
        ")

ELSEIF(WIN32 AND NOT KINK_BUILD_CONDA)

    # Create a qt.conf file.
    # This is required to let Qt search for its plugin modules in the program directory.
    FILE(WRITE "${KINK_BINARY_DIRECTORY}/qt.conf" "[Paths]\nPlugins = plugins/")
    INSTALL(CODE "
        FILE(WRITE \"\${CMAKE_INSTALL_PREFIX}/${KINK_RELATIVE_BINARY_DIRECTORY}/qt.conf\" \"[Paths]\\nPlugins = plugins/\")
        ")

ELSEIF(APPLE AND NOT KINK_BUILD_CONDA)

    # Install the Info.plist file in the app bundle.
    CONFIGURE_FILE("resources/Info.plist" "${Kink_BINARY_DIR}/${MACOSX_BUNDLE_NAME}.app/Contents/Info.plist")
    SET_TARGET_PROPERTIES(Kink PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${Kink_BINARY_DIR}/${MACOSX_BUNDLE_NAME}.app/Contents/Info.plist")

    # Copy the application icon into the resource directory.
    INSTALL(FILES "resources/kink.icns" DESTINATION "${KINK_RELATIVE_SHARE_DIRECTORY}")

    # Fix Mac app bundle.
    INCLUDE("${Kink_SOURCE_DIR}/cmake/FixupMacBundle.cmake")

ENDIF()

# Special steps needed to build Kink with Python scripting support.
IF(KINK_BUILD_PLUGIN_PYSCRIPT AND NOT KINK_BUILD_BASIC)

    # Make sure the Python library gets loaded at program startup. We need to do it
    # this way, because the Kink scripting plugins do not explicitly link the
    # Python interpreter library. They rely on it already being loaded into the
    # process memory (as is the case if the Kink Python modules are imported by an external interpreter).
    FIND_PACKAGE(Python3 REQUIRED COMPONENTS Interpreter Development)
    TARGET_LINK_LIBRARIES(Kink PRIVATE pybind11::headers Python3::Python)
    TARGET_COMPILE_DEFINITIONS(Kink PRIVATE "KINK_BUILD_PLUGIN_PYSCRIPT=1")
    TARGET_INCLUDE_DIRECTORIES(Kink PRIVATE "${CMAKE_SOURCE_DIR}/proprietary")

    IF(KINK_REDISTRIBUTABLE_PACKAGE AND LINUX)
        # Uninstall Python packages from the embedded interpreter that should not be part of the official distribution.
        INSTALL(CODE "${KINK_UNINSTALL_UNUSED_PYTHON_MODULES_CODE}")
    ENDIF()

ENDIF()

# In-process regression test for AmorphousCarbonTrackingModifier (see
# AmorphousCarbonSelfTestService in the Particles plugin). Builds a synthetic scenario in memory,
# runs it through the real modifier and checks every expected outcome; exits non-zero on any
# failed check. ENABLE_TESTING() at the top of the root CMakeLists.txt was previously vestigial --
# no add_test() had ever been registered in this fork. Not run under Emscripten, which cannot
# execute the resulting binary directly on the host.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME AmorphousCarbonSelfTest COMMAND Kink --nogui --carbon-track-selftest)
ENDIF()

# In-process regression test for the SOM clustering algorithm (see SomSelfTestService in the
# Particles plugin). Exercises SomAlgorithm's training/inference/id-mapping directly against
# synthetic, in-memory feature vectors -- no pipeline or GUI involvement. Not run under
# Emscripten, which cannot execute the resulting binary directly on the host.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME SomSelfTest COMMAND Kink --nogui --som-selftest)
ENDIF()

# In-process regression tests for the Time series, Time averaging and Reduce property modifiers
# (see AnalysisModifiersSelfTestService in the StdMod plugin). Build real pipelines over a synthetic dump
# with known attribute values.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME TimeSeriesSelfTest COMMAND Kink --nogui --time-series-selftest)
    ADD_TEST(NAME TimeAveragingSelfTest COMMAND Kink --nogui --time-averaging-selftest)
    ADD_TEST(NAME ReducePropertySelfTest COMMAND Kink --nogui --reduce-property-selftest)
    ADD_TEST(NAME DifferenceBetweenFramesSelfTest COMMAND Kink --nogui --difference-between-frames-selftest)
ENDIF()

# In-process regression test for the Spatial binning modifier (see SpatialBinningSelfTestService in
# the Particles plugin). Bins a synthetic 8-atom dump with known per-bin results.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME SpatialBinningSelfTest COMMAND Kink --nogui --spatial-binning-selftest)
ENDIF()

# In-process regression test for the Identify fcc planar faults modifier (see
# IdentifyFCCPlanarFaultsSelfTestService in the Particles plugin). Classifies a synthetic fcc stacking
# sequence with one twin boundary, one intrinsic stacking fault and one three-layer fault.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME PlanarFaultsSelfTest COMMAND Kink --nogui --planar-faults-selftest)
ENDIF()

# In-process regression test for the Dislocation analysis (DXA) modifier (see
# DislocationAnalysisSelfTestService in the CrystalAnalysis plugin). Screw dislocations in fcc and cubic
# diamond and perfect diamond crystals, with CNA and with PTM structure identification.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME DislocationAnalysisSelfTest COMMAND Kink --nogui --dxa-selftest)
ENDIF()

# In-process regression test for the Voronoi analysis modifier (see VoronoiAnalysisSelfTestService
# in the Particles plugin). 2D tessellation against known lattices and scipy; fcc as 3D regression.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME VoronoiSelfTest COMMAND Kink --nogui --voronoi-selftest)
ENDIF()

# In-process regression test for the Wigner-Seitz defect analysis modifier (see
# WignerSeitzSelfTestService in the Particles plugin). Perfect fcc crystal and one Frenkel pair,
# with the standard and the adaptive Wigner-Seitz cell.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME WignerSeitzSelfTest COMMAND Kink --nogui --wigner-seitz-selftest)
ENDIF()

# In-process regression test for the reference-free Delaunay vacancy analysis modifier (see
# DelaunayVacancySelfTestService in the Particles plugin). BCC and FCC crystals with known vacancies.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME DelaunayVacancySelfTest COMMAND Kink --nogui --delaunay-vacancy-selftest)
    ADD_TEST(NAME MLVacV4SelfTest COMMAND Kink --nogui --delaunay-vacancy-selftest --delaunay-vacancy-method combined)
    # Local mode, on a crystal that flowed, and a hot one that must not use it.
    ADD_TEST(NAME SbaLocalModeSelfTest COMMAND Kink --nogui --delaunay-vacancy-selftest "${CMAKE_SOURCE_DIR}/research/vacancy_analysis/datasets/sba_modes/fe_flowed.dump.gz"
        "${CMAKE_SOURCE_DIR}/research/vacancy_analysis/datasets/sba_modes/fe_900K_2x2x1.dump.gz")
ENDIF()
# Same test with a nonsensical lattice constant and no site output memorized as the user's defaults in the settings file, which the
# command-line service must ignore. QSettings reads XDG_CONFIG_HOME only on Linux and macOS (Windows: registry).
IF(NOT EMSCRIPTEN AND NOT WIN32)
    SET(_delaunay_user_config "${CMAKE_CURRENT_BINARY_DIR}/delaunay_vacancy_user_defaults_config")
    FILE(WRITE "${_delaunay_user_config}/${KINK_APPLICATION_NAME}/${KINK_APPLICATION_NAME}.conf" "[Particles]\nDelaunayVacancyModifier\\latticeConstant=0.9\nDelaunayVacancyModifier\\outputVacancySites=false\n")
    ADD_TEST(NAME DelaunayVacancyUserDefaultsSelfTest COMMAND Kink --nogui --delaunay-vacancy-selftest)
    SET_TESTS_PROPERTIES(DelaunayVacancyUserDefaultsSelfTest PROPERTIES ENVIRONMENT "XDG_CONFIG_HOME=${_delaunay_user_config}")
ENDIF()

# In-process regression test for the CSaransh defect analysis modifier (see CSaranshSelfTestService in the Particles
# plugin). BCC Fe with known vacancies and Frenkel pairs; parity with csaransh-pp: research/vacancy_analysis/scripts/csaransh_parity.py.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME CSaranshSelfTest COMMAND Kink --nogui --csaransh-selftest)
ENDIF()

# In-process regression test for the Calculate local entropy modifier (see
# CalculateLocalEntropySelfTestService in the Particles plugin). Compares against reference values measured with Pro 3.16.1.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME LocalEntropySelfTest COMMAND Kink --nogui --local-entropy-selftest)
ENDIF()

# In-process regression test for the Identify amorphous regions modifier (see
# IdentifyAmorphousRegionsSelfTestService in the Particles plugin). Compares against NumPy reference values from
# research/amorphous_detection/scripts/steinhardt_reference.py and amorphous_reference.py.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME AmorphousRegionsSelfTest COMMAND Kink --nogui --amorphous-regions-selftest)
ENDIF()

# In-process regression test for the Bond analysis modifier (see BondAnalysisSelfTestService in
# the Particles plugin). Exact histogram counts for a hand-built 4-atom bonded system.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME BondAnalysisSelfTest COMMAND Kink --nogui --bond-analysis-selftest)
ENDIF()

# In-process regression test for the covalent radius mode of the Create bonds modifier (see
# CreateBondsSelfTestService in the Particles plugin). Bond list compared with Kink Pro 3.16.1.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME CreateBondsSelfTest COMMAND Kink --nogui --create-bonds-selftest)
ENDIF()

# In-process regression test for the bond order rendering of the Bonds visual element (see
# BondsVisSelfTestService in the Particles plugin). Cylinder geometry generated without OpenGL.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME BondsVisSelfTest COMMAND Kink --nogui --bonds-vis-selftest)
ENDIF()

# In-process regression test for the region analysis of the Construct surface mesh modifier (see
# ConstructSurfaceSelfTestService in the Particles plugin). fcc crystal with two spherical pores.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME ConstructSurfaceSelfTest COMMAND Kink --nogui --construct-surface-selftest)
ENDIF()

# In-process regression test for the Shrink-wrap simulation box modifier (see ShrinkWrapBoxSelfTestService
# in the Particles plugin).
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME ShrinkWrapBoxSelfTest COMMAND Kink --nogui --shrink-wrap-selftest)
ENDIF()

# In-process regression test for the Find rings modifier (see FindRingsSelfTestService in the Particles plugin).
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME FindRingsSelfTest COMMAND Kink --nogui --find-rings-selftest)
ENDIF()

# In-process regression test for the Structure factor modifier (see StructureFactorSelfTestService in the
# Particles plugin). Compares with reference values obtained from Kink Pro for the same input.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME StructureFactorSelfTest COMMAND Kink --nogui --structure-factor-selftest)
ENDIF()

# In-process regression test for the Render LAMMPS regions modifier (see RenderLAMMPSRegionsSelfTestService in the
# Particles plugin). Compares with reference values obtained from Kink Pro for the same input.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME RenderLAMMPSRegionsSelfTest COMMAND Kink --nogui --lammps-regions-selftest)
ENDIF()

# In-process regression test for the Bader charge integration modifier (see BaderChargeIntegrationSelfTestService in the
# Particles plugin). Compares with reference values obtained from Kink Pro for the same input.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME BaderSelfTest COMMAND Kink --nogui --bader-selftest)
ENDIF()

# PNG/GIF/AVI/MP4/MOV output test (see VideoSelfTestService in Core). Only meaningful when ffmpeg was found at configure time.
GET_TARGET_PROPERTY(KINK_CORE_DEFINITIONS Core INTERFACE_COMPILE_DEFINITIONS)
IF(NOT EMSCRIPTEN AND "${KINK_CORE_DEFINITIONS}" MATCHES "KINK_VIDEO_OUTPUT_SUPPORT")
    ADD_TEST(NAME VideoSelfTest COMMAND Kink --nogui --video-selftest)
ENDIF()

# In-process regression test for the Bond order modifier (see BondOrderSelfTestService in the Particles plugin).
# Compares with reference results obtained from Kink Pro for the same molecules.
IF(NOT EMSCRIPTEN)
    ADD_TEST(NAME BondOrderSelfTest COMMAND Kink --nogui --bond-order-selftest)
ENDIF()

IF(NOT EMSCRIPTEN)
    # GUI smoke test of the editors of the modifiers ported from Kink Pro; runs the real main window off-screen.
    ADD_TEST(NAME GuiEditorsParticlesSelfTest COMMAND Kink --gui-editors-selftest particles)
    ADD_TEST(NAME GuiEditorsGridSelfTest COMMAND Kink --gui-editors-selftest grid)
    # A private config directory keeps parameters memorized in the user's settings file out of the test.
    # On Windows the native platform plugin is used (the main window stays hidden; the viewports still need
    # OpenGL 3.x, which the CI provides through Mesa) and Qt's messages are sent to stderr, since a
    # GUI-subsystem executable has no console.
    IF(WIN32)
        SET(_gui_test_env "QT_FORCE_STDERR_LOGGING=1")
    ELSE()
        SET(_gui_test_env "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/gui_editors_selftest_config")
    ENDIF()
    SET_TESTS_PROPERTIES(GuiEditorsParticlesSelfTest GuiEditorsGridSelfTest PROPERTIES
        ENVIRONMENT "${_gui_test_env}"
        TIMEOUT 400)
ENDIF()

# In-process regression test for the pipeline selection of the AI agent bridge (see
# AgentBridgeSelfTestService in the AIAgentGui plugin). Scene with several pipelines, some sharing a name.
IF(NOT EMSCRIPTEN AND TARGET AIAgentGui)
    ADD_TEST(NAME AgentBridgeSelfTest COMMAND Kink --nogui --agent-bridge-selftest)
ENDIF()
