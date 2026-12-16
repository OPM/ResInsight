cmake_minimum_required(VERSION 3.15)

project(cafTestApplication)

# Open GL
find_package(OpenGL)

# Qt

# Resource file
set(QRC_FILES ${QRC_FILES} textedit.qrc)
message("QRC_FILES: ${QRC_FILES}")

find_package(
  Qt6
  COMPONENTS
  REQUIRED Core Gui Widgets OpenGL Svg
)
set(QT_LIBRARIES Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::Svg)
qt_standard_project_setup()

option(USE_COMMAND_FRAMEWORK "Use Caf Command Framework" ON)

if(USE_COMMAND_FRAMEWORK)
  include_directories(${cafCommand_SOURCE_DIR})
  add_definitions(-DTAP_USE_COMMAND_FRAMEWORK)
endif(USE_COMMAND_FRAMEWORK)

set(PROJECT_FILES
    Main.cpp
    MainWindow.cpp
    MainWindow.h
    WidgetLayoutTest.cpp
    WidgetLayoutTest.h
    CustomObjectEditor.cpp
    CustomObjectEditor.h
    MenuItemProducer.cpp
    MenuItemProducer.h
    PdmObjects/ColorTriplet.h
    PdmObjects/ColorTriplet.cpp
    PdmObjects/DemoPdmObject.h
    PdmObjects/DemoPdmObject.cpp
    PdmObjects/DemoPdmObjectGroup.h
    PdmObjects/DemoPdmObjectGroup.cpp
    PdmObjects/ManyGroups.cpp
    PdmObjects/ManyGroups.h
    PdmObjects/SingleEditorPdmObject.h
    PdmObjects/SingleEditorPdmObject.cpp
    PdmObjects/SmallDemoPdmObject.h
    PdmObjects/SmallDemoPdmObject.cpp
    PdmObjects/SmallDemoPdmObjectA.h
    PdmObjects/SmallDemoPdmObjectA.cpp
    PdmObjects/SmallGridDemoPdmObject.h
    PdmObjects/SmallGridDemoPdmObject.cpp
    PdmObjects/TamComboBox.h
    PdmObjects/TamComboBox.cpp
    PdmObjects/LineEditAndPushButtons.h
    PdmObjects/LineEditAndPushButtons.cpp
    PdmObjects/LabelsAndHyperlinks.h
    PdmObjects/LabelsAndHyperlinks.cpp
    PdmObjects/ApplicationEnum.h
    PdmObjects/ApplicationEnum.cpp
    PdmObjects/OptionalFields.h
    PdmObjects/OptionalFields.cpp
    PdmObjects/ValidationTest.h
    PdmObjects/ValidationTest.cpp
    PdmObjects/ReentrantEditorRebuild.h
    PdmObjects/ReentrantEditorRebuild.cpp
    PdmObjects/GroupVisibilityByEnum.h
    PdmObjects/GroupVisibilityByEnum.cpp
    PdmObjects/NotesTestObject.h
    PdmObjects/NotesTestObject.cpp
)

qt_add_executable(
  ${PROJECT_NAME}
  MACOSX_BUNDLE
  ${PROJECT_FILES}
  ${MOC_SOURCE_FILES}
  ${QRC_FILES}
  $<TARGET_OBJECTS:cafCommandFeatures> # Needed for cmake version < 3.12. Remove
  # when we can use target_link_libraries with OBJECT libraries
)

set_target_properties(${PROJECT_NAME} PROPERTIES AUTORCC ON)

set(TAP_LINK_LIBRARIES cafUserInterface)

if(USE_COMMAND_FRAMEWORK)
  set(TAP_LINK_LIBRARIES
      ${TAP_LINK_LIBRARIES} cafCommand
      # cafCommandFeatures # Not possible using cmake version < 3.12. Use when
      # we can use target_link_libraries with OBJECT libraries
  )
endif(USE_COMMAND_FRAMEWORK)

# According to ivarun this is needed on OpenSuse, and Fedora. See:
# https://github.com/OPM/ResInsight/pull/7
if(${CMAKE_SYSTEM_NAME} MATCHES "Linux")
  list(APPEND EXTERNAL_LINK_LIBRARIES rt pthread)
endif()

target_link_libraries(
  ${PROJECT_NAME} PRIVATE ${TAP_LINK_LIBRARIES} ${QT_LIBRARIES}
                          ${EXTERNAL_LINK_LIBRARIES}
)

# Make the executable runnable from its own folder (platform plugins etc.)
if(WIN32 AND TARGET Qt6::windeployqt)
  add_custom_command(
    TARGET ${PROJECT_NAME}
    POST_BUILD
    COMMAND Qt6::windeployqt --no-translations $<TARGET_FILE:${PROJECT_NAME}>
  )
endif()

foreach(qtlib ${QT_LIBRARIES})
  add_custom_command(
    TARGET ${PROJECT_NAME}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:${qtlib}>
            $<TARGET_FILE_DIR:${PROJECT_NAME}>
  )

  # Copy the matching pdb file, if present, to get symbols when debugging
  if(MSVC)
    add_custom_command(
      TARGET ${PROJECT_NAME}
      POST_BUILD
      COMMAND
        ${CMAKE_COMMAND} -DBINARY_FILE=$<TARGET_FILE:${qtlib}>
        -DDESTINATION_DIR=$<TARGET_FILE_DIR:${PROJECT_NAME}> -P
        ${CMAKE_CURRENT_LIST_DIR}/../../cmake/CopyPdbIfExists.cmake
    )
  endif()
endforeach(qtlib)

# Install
install(
  TARGETS ${PROJECT_NAME}
  BUNDLE DESTINATION .
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_app_script(
  TARGET ${PROJECT_NAME} OUTPUT_SCRIPT deploy_script
  NO_UNSUPPORTED_PLATFORM_ERROR NO_TRANSLATIONS
)
install(SCRIPT ${deploy_script})

if(${CMAKE_SYSTEM_NAME} MATCHES "Linux")
  set(CPACK_GENERATOR TGZ)
elseif(${CMAKE_SYSTEM_NAME} MATCHES "Windows")
  set(CPACK_GENERATOR ZIP)
endif()

include(CPack)
