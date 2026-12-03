set(SOURCE_GROUP_SOURCE_FILES
    ${CMAKE_CURRENT_LIST_DIR}/RicAppendHistogramForEnsembleParameterFeature.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RicAppendHistogramPlotForEnsembleParameterFeature.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RicNewDefaultHistogramPlotFeature.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RicNewHistogramCurveFeature.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RicNewHistogramMultiPlotFeature.cpp
    ${CMAKE_CURRENT_LIST_DIR}/RicPasteHistogramCurveFeature.cpp
)

list(APPEND COMMAND_CODE_SOURCE_FILES ${SOURCE_GROUP_SOURCE_FILES})
