set(SOURCE_GROUP_SOURCE_FILES
    ${CMAKE_CURRENT_LIST_DIR}/RigCompletionData.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigCompletionDataGridCell.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigEclipseToStimPlanCellTransmissibilityCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigEclipseToThermalCellTransmissibilityCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigTransmissibilityCondenser.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigFractureTransmissibilityEquations.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigWellPathStimplanIntersector.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigVirtualPerforationTransmissibilities.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigEclipseToStimPlanCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigPerforationCellFilterEvaluator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigPerforationTransmissibilityEquations.cpp
)

list(APPEND CODE_SOURCE_FILES ${SOURCE_GROUP_SOURCE_FILES})
