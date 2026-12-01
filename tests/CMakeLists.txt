# CTests

# Compile the modules that we use into a library
set(MATHPLOT_TESTS_MODULES
  ${MPLOT_MATHS_CORE_MODULES}
  ${MPLOT_MATHS_READCURVES_MODULES}
  ${MPLOT_READCURVES_MODULES}
  ${MPLOT_MATHS_VISUALMODEL_MODULES}
  ${MPLOT_CORE_MODULES}
  ${PROJECT_SOURCE_DIR}/mplot/HexGridVisual.cppm
  ${PROJECT_SOURCE_DIR}/mplot/GraphVisual.cppm
  ${PROJECT_SOURCE_DIR}/mplot/GraphVisual.cppm
  ${PROJECT_SOURCE_DIR}/mplot/QuiverVisual.cppm
  ${PROJECT_SOURCE_DIR}/mplot/ScatterVisual.cppm
)
list(REMOVE_DUPLICATES MATHPLOT_TESTS_MODULES)
add_library(mathplot_tests STATIC)
if(${MPLOT_COMPILE_CORE_AS_MODULES})
  target_compile_definitions(mathplot_tests PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
endif()
target_sources(mathplot_tests PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${MATHPLOT_TESTS_MODULES}
)
set(MATHPLOT_TESTS_INCLUDES
  ${PROJECT_SOURCE_DIR}
  ${OPENGL_INCLUDE_DIR} ${GLFW3_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS}
)
target_include_directories(mathplot_tests AFTER PRIVATE ${MATHPLOT_TESTS_INCLUDES})
#if (NOT HAVE_RAPIDXML)
#  target_include_directories(mathplot_tests AFTER PRIVATE ${PROJECT_SOURCE_DIR}/include/rapidxml-1.13)
#endif() # else we have it in a directory included by default in the path

if(${glfw3_FOUND})
  add_executable(testbezderiv3 testbezderiv3.cpp)
  target_compile_definitions(testbezderiv3 PUBLIC FLT=double)
  target_link_libraries(testbezderiv3 mathplot_tests OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)
  target_include_directories(testbezderiv3 AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(testbezderiv3 PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()
  add_test(testbezderiv3 testbezderiv3)

  add_executable(testVisCoordArrows testVisCoordArrows.cpp)
  target_link_libraries(testVisCoordArrows mathplot_tests OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)
  target_include_directories(testVisCoordArrows AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(testVisCoordArrows PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()

  add_executable(testVisRemoveModel testVisRemoveModel.cpp)
  target_link_libraries(testVisRemoveModel mathplot_tests OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)
  target_include_directories(testVisRemoveModel AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(testVisRemoveModel PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()

  # Test elliptical HexGrid code (visualized with mplot::Visual)
  add_executable(test_ellipseboundary test_ellipseboundary.cpp)
  target_link_libraries(test_ellipseboundary mathplot_tests OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)
  target_include_directories(test_ellipseboundary AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(test_ellipseboundary PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()

  # Test circular HexGrid code
  add_executable(test_circleboundary test_circleboundary.cpp)
  target_link_libraries(test_circleboundary mathplot_tests OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)
  target_include_directories(test_circleboundary AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(test_circleboundary PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()
endif()

# Test the colour mapping
add_executable(testColourMap testColourMap.cpp)
target_link_libraries(testColourMap mathplot_tests)
add_test(testColourMap testColourMap)

add_executable(testrgbhsv testrgbhsv.cpp)
target_link_libraries(testrgbhsv mathplot_tests)
add_test(testrgbhsv testrgbhsv)

# mplot::tools
add_executable(testTools testTools.cpp)
target_link_libraries(testTools mathplot_tests)
add_test(testTools testTools)

add_executable(testloadpng testloadpng.cpp)
target_link_libraries(testloadpng mathplot_tests)
add_test(testloadpng testloadpng)

add_executable(testgraphnumberformat testgraphnumberformat.cpp)
target_link_libraries(testgraphnumberformat mathplot_tests)
add_test(testgraphnumberformat testgraphnumberformat)

add_executable(testmaketicks testmaketicks.cpp)
target_link_libraries(testmaketicks mathplot_tests)
add_test(testmaketicks testmaketicks)

add_executable(testmakeformatticks testmakeformatticks.cpp)
target_link_libraries(testmakeformatticks mathplot_tests)
add_test(testmakeformatticks testmakeformatticks)

add_executable(unordered_map_vec_set unordered_map_vec_set.cpp)
target_link_libraries(unordered_map_vec_set mathplot_tests)
add_test(unordered_map_vec_set unordered_map_vec_set)
