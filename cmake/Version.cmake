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

# This file defines release version information.

# This is the canonical program version number:
SET(KINK_VERSION_MAJOR         "3")
SET(KINK_VERSION_MINOR         "14")
SET(KINK_VERSION_REVISION      "1")

# The following version number is used to tag the file format of .kink session state files.
#
# Instructions: Increment the following version counter every time the .kink file format
# changes in a backward-incompatible way.
#
# Format version 30006 - Kink ver>3.2.1: TimeAveragingModifier changed.
# Format version 30007 - Kink ver>3.3.5: New DataObject framework. Removed PropertyStorage class. Introduced PythonScriptDelegate class.
# Format version 30008 - Kink ver>3.5.4: Added viewport layouts.
# Format version 30009 - Kink ver>=3.8.0: New DataSet structure (per-viewport Scene, per-scene AnimationSettings, new AnimationTime data type)
# Format version 30010 - Kink ver>=3.9.0: New property data types (Float32, Float64, Int8)
# Format version 30011 - Kink ver>=3.9.3: Renamed and/or merged several classes, added RemoteExportSettings to dataset
# Format version 30012 - Kink ver>=3.11.0: Added reference field flag PROPERTY_FIELD_DONT_SAVE_TARGET
# Format version 30013 - Kink ver>=3.12.0: Removed weak reference fields. Serialized classes can be tagged as "nonessential". Split Pipeline class from SceneNode class.
# Format version 30014 - Kink ver>=3.14.0: Use AnimationFrameLabel class instead of QString to store animation frame labels.
SET(KINK_FILE_FORMAT_VERSION   "30014")

# The application's default version string:
SET(KINK_VERSION_STRING "${KINK_VERSION_MAJOR}.${KINK_VERSION_MINOR}.${KINK_VERSION_REVISION}")

# Extract revision number from Git repository to tag development builds of Kink.
FIND_PACKAGE(Git)
IF(GIT_FOUND AND KINK_USE_GIT_REVISION_NUMBER)
    # Get the current commit hash:
    EXECUTE_PROCESS(COMMAND "${GIT_EXECUTABLE}" "rev-parse" "--short" "HEAD"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE GIT_RESULT_VAR1
        OUTPUT_VARIABLE GIT_COMMIT_REV_STRING
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    # Get the current git branch:
    EXECUTE_PROCESS(COMMAND "${GIT_EXECUTABLE}" "rev-parse" "--abbrev-ref" "HEAD"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE GIT_RESULT_VAR2
        OUTPUT_VARIABLE GIT_BRANCH_REV_STRING
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    IF(GIT_RESULT_VAR1 STREQUAL "0" AND GIT_RESULT_VAR2 STREQUAL "0")
        SET(KINK_VERSION_STRING "${KINK_VERSION_MAJOR}.${KINK_VERSION_MINOR}.${KINK_VERSION_REVISION}-dev-${GIT_BRANCH_REV_STRING}-${GIT_COMMIT_REV_STRING}")
    ENDIF()
ENDIF()

# The application's name shown in the main window's title bar:
SET(KINK_APPLICATION_NAME "Kink")
IF(KINK_APPLICATION_NAME_OVERRIDE)
    SET(KINK_APPLICATION_NAME "${KINK_APPLICATION_NAME_OVERRIDE}")
ENDIF()

# The copyright notice shown in the application's About dialog:
STRING(TIMESTAMP KINK_CURRENT_YEAR "%Y")
SET(KINK_COPYRIGHT_NOTICE
    "<p>Atomistic defect analysis and visualization <br>for particle-based simulations.</p>\
     <p>Copyright (C) ${KINK_CURRENT_YEAR}, Kink contributors</p>\
     <p>Based on OVITO Basic, Copyright (C) 2025, OVITO GmbH, Germany.<br>\
     Kink is not affiliated with or endorsed by OVITO GmbH.</p>\
     <p>\
     This is free, open-source software, and you are welcome to redistribute\
     it under certain conditions. See the user manual for copying conditions.</p>")
IF(KINK_COPYRIGHT_NOTICE_OVERRIDE)
    SET(KINK_COPYRIGHT_NOTICE "${KINK_COPYRIGHT_NOTICE_OVERRIDE}")
ENDIF()

# Export variables to parent scope.
GET_DIRECTORY_PROPERTY(_hasParent PARENT_DIRECTORY)
IF(_hasParent)
    SET(KINK_VERSION_MAJOR "${KINK_VERSION_MAJOR}" PARENT_SCOPE)
    SET(KINK_VERSION_MINOR "${KINK_VERSION_MINOR}" PARENT_SCOPE)
    SET(KINK_VERSION_REVISION "${KINK_VERSION_REVISION}" PARENT_SCOPE)
    SET(KINK_VERSION_STRING "${KINK_VERSION_STRING}" PARENT_SCOPE)
    SET(KINK_APPLICATION_NAME "${KINK_APPLICATION_NAME}" PARENT_SCOPE)
    SET(KINK_COPYRIGHT_NOTICE "${KINK_COPYRIGHT_NOTICE}" PARENT_SCOPE)
ENDIF()