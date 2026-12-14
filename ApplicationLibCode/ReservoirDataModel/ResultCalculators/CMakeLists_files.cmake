set(SOURCE_GROUP_SOURCE_FILES
    ${CMAKE_CURRENT_LIST_DIR}/RigEclipseResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigEclipseResultCalculatorRegistry.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigSoilResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigSwatResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigSgasResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigFaultDistanceCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigFaultDistanceResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigSelectedFaultDistanceResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigMobilePoreVolumeResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigAquiferNumberResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigIndexIjkResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigGridQualityResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigOilVolumeResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigCellVolumeResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigAllanResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigCellsWithNncsCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigPorvSoilSgasResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigCompletionTypeResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigCombinedResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigTransmissibilityCalcTools.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigRiTransResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigRiMultResultCalculator.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RigRiTransByAreaResultCalculator.cpp
)

list(APPEND CODE_SOURCE_FILES ${SOURCE_GROUP_SOURCE_FILES})
