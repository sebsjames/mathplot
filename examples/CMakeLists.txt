set(MATHPLOT_EXAMPLES_MODULES
  ${MPLOT_CORE_MODULES}
  ${MPLOT_READCURVES_MODULES}
  ${MPLOT_ALL_VISUALMODEL_MODULES}
  ${SM_BOOTSTRAP_MODULES}
  ${SM_RUNGEKUTTA4_MODULES}
  ${SM_HEXFFT_MODULES}
  ${SM_PCA_MODULES}
  ${SM_ANNEAL_MODULES}
)
list(REMOVE_DUPLICATES MATHPLOT_EXAMPLES_MODULES)
add_library(mathplot_examples STATIC)
target_sources(mathplot_examples PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${MATHPLOT_EXAMPLES_MODULES}
)
if(${MPLOT_COMPILE_CORE_AS_MODULES})
  target_compile_definitions(mathplot_examples PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
endif()
set(MATHPLOT_EXAMPLES_INCLUDES
  ${PROJECT_SOURCE_DIR}
  ${OPENGL_INCLUDE_DIR} ${GLFW3_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS}
)
target_include_directories(mathplot_examples AFTER PRIVATE ${MATHPLOT_EXAMPLES_INCLUDES})
target_link_libraries(mathplot_examples OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)

# A short macro for compiling our standard examples
macro(mplot_example_executable targetname singlesourcefile)
  add_executable(${targetname} ${singlesourcefile})
  target_include_directories(${targetname} AFTER PRIVATE ${PROJECT_SOURCE_DIR})
  target_link_libraries(${targetname} mathplot_examples)
  if(${MPLOT_COMPILE_CORE_AS_MODULES})
    target_compile_definitions(${targetname} PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
  endif()
endmacro()

mplot_example_executable(helloworld helloworld.cpp)
mplot_example_executable(rod rod.cpp)
mplot_example_executable(rod_with_normals rod_with_normals.cpp)
mplot_example_executable(ellipsoid ellipsoid.cpp)
mplot_example_executable(geodesic geodesic.cpp)
mplot_example_executable(vectorvis vectorvis.cpp)
mplot_example_executable(planevis planevis.cpp)
mplot_example_executable(obb_collisions obb_collisions.cpp)
# Demo of sm::rungekutta4, the 4th order Runge-Kutta ODE solver
mplot_example_executable(rungekutta rungekutta.cpp)

# Note that for graph1, we DON'T use the static library mathplot_examples, just as a standalone example
add_executable(graph1 graph1.cpp)
if(${MPLOT_COMPILE_CORE_AS_MODULES})
  target_compile_definitions(graph1 PRIVATE MPLOT_COMPILE_CORE_AS_MODULES)
endif()
target_include_directories(graph1 AFTER PRIVATE
  ${OPENGL_INCLUDE_DIR} ${GLFW3_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS} ${PROJECT_SOURCE_DIR}
)
target_sources(graph1 PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES
  ${MPLOT_CORE_MODULES}
  ${PROJECT_SOURCE_DIR}/mplot/GraphVisual.cppm
)
target_link_libraries(graph1 OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)

# sm::grid visualization example
mplot_example_executable(grid_simple grid_simple.cpp)
# grid_simple, but orthographic view is the default
mplot_example_executable(grid_ortho grid_simple.cpp)
target_compile_definitions(grid_ortho PUBLIC ORTHOGRAPHIC=1)
# similar to grid_simple but with a random value for the pixel which highlight better the different perspective
# mplot::Grid is runtime-configured
mplot_example_executable(grid_simple_rand grid_simple_rand.cpp)
# grid_simple_rand, but orthographic view is the default
mplot_example_executable(grid_ortho_rand grid_simple_rand.cpp)
target_compile_definitions(grid_ortho_rand PUBLIC ORTHOGRAPHIC=1)

mplot_example_executable(grid_image grid_image.cpp)
mplot_example_executable(grid_border grid_border.cpp)
mplot_example_executable(grid_border2 grid_border2.cpp)
mplot_example_executable(grid_layout grid_layout.cpp)

if(NOT APPLE)
  # Instancing also not available on Apple (limited to OpenGL 4.1)
  mplot_example_executable(breadcrumbs breadcrumbs.cpp)
  target_link_libraries(breadcrumbs mathplot_examples)
endif()

mplot_example_executable(showcase showcase.cpp)
mplot_example_executable(hexgrid hexgrid.cpp)
mplot_example_executable(hexgrid_single hexgrid_single.cpp)
mplot_example_executable(hexgrid_draw_ellipse hexgrid_draw_ellipse.cpp)
mplot_example_executable(hexgrid_transforms hexgrid_transforms.cpp)
mplot_example_executable(hexgrid_boundary hexgrid_boundary.cpp)
mplot_example_executable(hexgrid_fft hexgrid_fft.cpp)
mplot_example_executable(model_crawler model_crawler.cpp)
mplot_example_executable(voronoi_random voronoi_random.cpp)
mplot_example_executable(voronoi_random_orbit voronoi_random_orbit.cpp)

# The rosenbrock examples don't compile on Clang-18 (not sure about 19)
if(NOT (CMAKE_CXX_COMPILER_ID MATCHES Clang AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 20.1))
  mplot_example_executable(rosenbrock rosenbrock.cpp)
  target_compile_definitions(rosenbrock PUBLIC FLT=float)
  mplot_example_executable(rosenbrock_asa rosenbrock_asa.cpp)
  target_compile_definitions(rosenbrock_asa PUBLIC FLT=float VISUALISE)
endif()

mplot_example_executable(visual visual.cpp) # Basic mplot::Visual class example
mplot_example_executable(convolve convolve.cpp)

# Plots a surface, counts (and shows) the frames per second
mplot_example_executable(fps fps.cpp)
if(OpenMP_CXX_FOUND)
  target_compile_options(fps PRIVATE "${OpenMP_CXX_FLAGS}")
  target_link_libraries(fps OpenMP::OpenMP_CXX)
else()
  target_link_libraries(fps)
endif()

mplot_example_executable(fps_with_profiler fps_with_profiler.cpp)
if(OpenMP_CXX_FOUND)
  target_compile_options(fps_with_profiler PRIVATE "${OpenMP_CXX_FLAGS}")
  target_link_libraries(fps_with_profiler OpenMP::OpenMP_CXX)
else()
  target_link_libraries(fps_with_profiler)
endif()

if(NOT CMAKE_CXX_COMPILER_ID MATCHES GNU) ## GCC won't compile CartGrid based code.
  mplot_example_executable(cartgrid cartgrid.cpp)
  # Repeated removal and re-addition of VisualModels to check memory stability
  mplot_example_executable(cartgrid_colourbar_repeat cartgrid_colourbar_repeat.cpp)
  mplot_example_executable(convolve_rect convolve_rect.cpp)
endif()

# Adaptive Simulated Annealing algo on a made up objective
mplot_example_executable(anneal_asa anneal_asa.cpp)
target_compile_definitions(anneal_asa PUBLIC VISUALISE)

add_executable(anneal_asa_novis anneal_asa.cpp)
set(ANNEAL_ASA_NOVIS_MODULES
  ${MPLOT_MATHS_CORE_MODULES}
  ${MPLOT_MATHS_HEXGRID_MODULES}
  ${SM_ANNEAL_MODULES}
)
list(REMOVE_DUPLICATES ANNEAL_ASA_NOVIS_MODULES)
target_sources(anneal_asa_novis PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${ANNEAL_ASA_NOVIS_MODULES}
)

# Adaptive Simulated Annealing algo on objective from Bohachevsky
mplot_example_executable(anneal_boha anneal_asa.cpp)
target_compile_definitions(anneal_boha PUBLIC USE_BOHACHEVSKY_FUNCTION VISUALISE)

# Like HexGrid::resampleImage, this one uses an omp call that only works on Mac with
# libomp, so avoid compiling this example on a Mac.
if(NOT APPLE)
  mplot_example_executable(grid_resampled_image grid_resampled_image.cpp)
  if(OpenMP_CXX_FOUND)
    target_link_libraries(grid_resampled_image OpenMP::OpenMP_CXX)
  endif()
endif()

mplot_example_executable(unicode_coordaxes unicode_coordaxes.cpp)
mplot_example_executable(colourbar colourbar.cpp)
mplot_example_executable(colourbar_interactive colourbar_interactive.cpp)
mplot_example_executable(scatter_hex_mercator scatter_hex_mercator.cpp)
mplot_example_executable(graph_coords graph_coords.cpp)
mplot_example_executable(graph_twinax graph_twinax.cpp)
mplot_example_executable(graph_spline graph_spline.cpp)
mplot_example_executable(graph_incoming_data graph_incoming_data.cpp)
mplot_example_executable(graph_incoming_data_rescale graph_incoming_data_rescale.cpp)
mplot_example_executable(graph_line graph_line.cpp)
mplot_example_executable(graph_line_xcross graph_line_xcross.cpp)
mplot_example_executable(graph_distributions graph_distributions.cpp)
mplot_example_executable(graph_dynamic_x2 graph_dynamic_x2.cpp)
mplot_example_executable(graph_fouraxes graph_fouraxes.cpp)
mplot_example_executable(graph_rightaxis graph_rightaxis.cpp)
mplot_example_executable(graph_dynamic_sine graph_dynamic_sine.cpp)
mplot_example_executable(graph_dynamic_sine_rescale graph_dynamic_sine_rescale.cpp)
mplot_example_executable(graph_change_xaxis graph_change_xaxis.cpp)
mplot_example_executable(graph_bar graph_bar.cpp)
mplot_example_executable(graph_logist graph_logist.cpp)
mplot_example_executable(graph_randomwalk graph_randomwalk.cpp)
target_sources(graph_randomwalk PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES
  ${PROJECT_SOURCE_DIR}/maths/sm/random_walk.cppm
)
mplot_example_executable(linregr linregr.cpp)
# A selection of graph programs don't compile on Clang-18 (not sure about 19)
if(NOT (CMAKE_CXX_COMPILER_ID MATCHES Clang AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 20.1))
  mplot_example_executable(graph_histo graph_histo.cpp)
  mplot_example_executable(randvec randvec.cpp)
  mplot_example_executable(vonmises vonmises.cpp)
endif()

##### End graph examples

mplot_example_executable(cone cone.cpp)
mplot_example_executable(healpix healpix.cpp)
mplot_example_executable(ring ring.cpp)
mplot_example_executable(pointrows pointrows.cpp)
mplot_example_executable(pointrows_mesh pointrows.cpp)
target_compile_definitions(pointrows_mesh PUBLIC MESH=1)
mplot_example_executable(txt txt.cpp)
mplot_example_executable(tri tri.cpp)
mplot_example_executable(geodesic_ce geodesic_ce.cpp)
target_sources(geodesic_ce PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${PROJECT_SOURCE_DIR}/mplot/GeodesicVisualCE.cppm
)
mplot_example_executable(quads quads.cpp)
mplot_example_executable(quadsmesh quads.cpp)
target_compile_definitions(quadsmesh PUBLIC MESH=1)

mplot_example_executable(hexgrid_image hexgrid_image.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image OpenMP::OpenMP_CXX)
endif()

mplot_example_executable(hexgrid_image_fft hexgrid_image_fft.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_fft OpenMP::OpenMP_CXX)
endif()

mplot_example_executable(hexgrid_image_mask hexgrid_image_mask.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_mask OpenMP::OpenMP_CXX)
endif()

mplot_example_executable(hexgrid_image_rect hexgrid_image_rect.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_rect OpenMP::OpenMP_CXX)
endif()

mplot_example_executable(hexgrid_image_onsphere hexgrid_image_onsphere.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_onsphere OpenMP::OpenMP_CXX)
endif()

mplot_example_executable(helloversion helloversion.cpp)
mplot_example_executable(myvisual myvisual.cpp)
mplot_example_executable(grid_flat_dynamic grid_flat_dynamic.cpp)
mplot_example_executable(colourmap_test colourmap_test.cpp)
mplot_example_executable(colourmap_browser colourmap_browser.cpp)
mplot_example_executable(hsvwheel hsvwheel.cpp)
mplot_example_executable(cyclic_colour cyclic_colour.cpp)
mplot_example_executable(colourmaps_desaturating colourmaps_desaturating.cpp)
mplot_example_executable(colourmaps_other colourmaps_other.cpp)
mplot_example_executable(colourmaps_crameri colourmaps_crameri.cpp)
mplot_example_executable(colourmaps_cet colourmaps_cet.cpp)
mplot_example_executable(colourmaps_lenthe colourmaps_lenthe.cpp)
mplot_example_executable(colourmaps_matplotlib colourmaps_matplotlib.cpp)
mplot_example_executable(colourmaps_mono colourmaps_mono.cpp)
mplot_example_executable(colourmaps_hsv1d colourmaps_hsv1d.cpp)
mplot_example_executable(logisticmap logisticmap.cpp)
mplot_example_executable(quiver quiver.cpp)
mplot_example_executable(rotating_models rotating_models.cpp)
mplot_example_executable(scatter scatter.cpp)
mplot_example_executable(scatter_ico scatter_ico.cpp)
mplot_example_executable(scatter_geodesic scatter_geodesic.cpp)

# Instancing also not available on Apple (which has been limited to OpenGL 4.1)
if(NOT APPLE)
  mplot_example_executable(scatter_instanced scatter_instanced.cpp)
endif()

mplot_example_executable(scatter_dynamic scatter_dynamic.cpp)
mplot_example_executable(duochrome duochrome.cpp)
mplot_example_executable(twowindows twowindows.cpp)
mplot_example_executable(twowindows_mutex twowindows_mutex.cpp)
mplot_example_executable(threewindows threewindows.cpp)
mplot_example_executable(rod_pan rod_pan.cpp)
mplot_example_executable(grating grating.cpp)
mplot_example_executable(sphere sphere.cpp)
mplot_example_executable(icosahedron icosahedron.cpp)

set(TESTCE_MODULES
  ${SM_MATHCONST_MODULES}
  ${SM_CONSTEXPR_MATH_MODULES}
  ${SM_INTERVAL_MODULES}
  ${SM_POLYSOLVE_MODULES}
  ${SM_BESSEL_I0_MODULES}
  ${SM_RANDOM_MODULES}
  ${SM_VEC_MODULES}
  ${SM_VVEC_MODULES}
  ${SM_ALGO_MODULES}
  ${SM_QUATERNION_MODULES}
  ${SM_GEOMETRY_POLYHEDRA_MODULES}
)
list(REMOVE_DUPLICATES TESTCE_MODULES)
add_executable(testce testce.cpp)
target_sources(testce PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR} FILES ${TESTCE_MODULES})

mplot_example_executable(geodesic_with_normals geodesic_with_normals.cpp)
mplot_example_executable(draw_triangles draw_triangles.cpp)
mplot_example_executable(draw_triangles_intersections draw_triangles_intersections.cpp)
mplot_example_executable(voronoi_boundary voronoi_boundary.cpp)
mplot_example_executable(voronoi_rectangular voronoi_rectangular.cpp)
mplot_example_executable(voronoi_vectordata voronoi_vectordata.cpp)
mplot_example_executable(voronoi_function voronoi_function.cpp)
mplot_example_executable(voronoi_function_flat voronoi_function_flat.cpp)
mplot_example_executable(voronoi_delaunay voronoi_delaunay.cpp)
mplot_example_executable(voronoi_fixed voronoi_fixed.cpp)
mplot_example_executable(voronoi_fixed_xz voronoi_fixed_xz.cpp)
mplot_example_executable(voronoi_fixed_nearlyz voronoi_fixed_nearlyz.cpp)
mplot_example_executable(rectangle rectangle.cpp)
mplot_example_executable(rhombo rhombo.cpp)
mplot_example_executable(rhombo_scene rhombo_scene.cpp)
mplot_example_executable(rhombo_scene2 rhombo_scene2.cpp)
mplot_example_executable(cube cube.cpp)

# Eigen finding is not reliable on Github Mac OS runners
if(NOT APPLE)
  if(Eigen3_FOUND)
    mplot_example_executable(cubetrans cubetrans.cpp)
    target_include_directories(cubetrans BEFORE PRIVATE ${EIGEN3_INCLUDE_DIR})
  endif(Eigen3_FOUND)
endif()

mplot_example_executable(cubetrans2 cubetrans2.cpp)
# Demo of sm::math's bootstrap implementation
mplot_example_executable(bootstrap bootstrap.cpp)
mplot_example_executable(vvec_convolve vvec_convolve.cpp)
mplot_example_executable(vvec_gauss vvec_gauss.cpp)
mplot_example_executable(vvec_rgb_gaussians vvec_rgb_gaussians.cpp)
mplot_example_executable(vvec_smoothgauss vvec_smoothgauss.cpp)
mplot_example_executable(quit_callback quit_callback.cpp)
mplot_example_executable(izhikevich izhikevich.cpp)
mplot_example_executable(bools bools.cpp)
mplot_example_executable(izhikevich_alt izhikevich_alt.cpp)
mplot_example_executable(curvytelly curvytelly.cpp)
mplot_example_executable(curvytelly_pipe curvytelly_pipe.cpp)
mplot_example_executable(curvytelly_chequered_pipe curvytelly_chequered_pipe.cpp)
mplot_example_executable(lighting_test lighting_test.cpp)
mplot_example_executable(lines lines.cpp)
mplot_example_executable(line line.cpp)

add_executable(maketicks maketicks.cpp)
set(MAKETICKS_MODULES
  ${SM_INTERVAL_MODULES}
  ${SM_ALGO_MODULES}
  ${SM_VVEC_MODULES}
  ${PROJECT_SOURCE_DIR}/mplot/graphing.cppm
)
list(REMOVE_DUPLICATES MAKETICKS_MODULES)
target_sources(maketicks PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${MAKETICKS_MODULES}
)

mplot_example_executable(coordarrows coordarrows.cpp)
mplot_example_executable(frames frames.cpp)
mplot_example_executable(sph_to_cart sph_to_cart.cpp)
mplot_example_executable(polar polar.cpp)
mplot_example_executable(zernike_radial zernike_radial.cpp)
mplot_example_executable(zernike zernike.cpp)
mplot_example_executable(trace_boundary trace_boundary.cpp)
mplot_example_executable(ellipse_pca ellipse_pca.cpp)

if(0) # During development

  # Examples showing how to use mathplot with Qt. Compiled only if
  # find_package found Qt5
  if(Qt5_FOUND)
    add_subdirectory(qt)
  endif()

  # Disabled as haven't figured out a GL multi-context scheme for wx windows
  #if(wxWidgets_FOUND)
  #  add_subdirectory(wx)
  #endif()

  if(OpenGL_EGL_FOUND)
    add_subdirectory(pi)
  endif()

  # Screenshots used in the documentation/reference website
  if(BUILD_DOC_SCREENSHOTS)
    add_subdirectory(docs)
  endif()

endif(0)
