set(MORPHPLOT_EXAMPLES_MODULES
  ${MPLOT_CORE_MODULES}
  ${MPLOT_READCURVES_MODULES}
  ${MPLOT_ALL_VISUALMODEL_MODULES}
  ${SM_BOOTSTRAP_MODULES}
  ${SM_RUNGEKUTTA4_MODULES}
  ${SM_HEXFFT_MODULES}
  ${SM_PCA_MODULES}
  ${SM_ANNEAL_MODULES}
)
list(REMOVE_DUPLICATES MORPHPLOT_EXAMPLES_MODULES)
add_library(morphplot_examples STATIC)
target_sources(morphplot_examples PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${MORPHPLOT_EXAMPLES_MODULES}
)
set(MORPHPLOT_EXAMPLES_INCLUDES
  ${PROJECT_SOURCE_DIR}
  ${OPENGL_INCLUDE_DIR} ${GLFW3_INCLUDE_DIR} ${FREETYPE_INCLUDE_DIRS}
)
target_include_directories(morphplot_examples AFTER PRIVATE ${MORPHPLOT_EXAMPLES_INCLUDES})
target_link_libraries(morphplot_examples OpenGL::GL glfw Freetype::Freetype glad mplot_fontdata)

add_executable(helloworld helloworld.cpp)
target_link_libraries(helloworld morphplot_examples)

add_executable(rod rod.cpp)
target_link_libraries(rod morphplot_examples)

add_executable(rod_with_normals rod_with_normals.cpp)
target_link_libraries(rod_with_normals morphplot_examples)

add_executable(ellipsoid ellipsoid.cpp)
target_link_libraries(ellipsoid morphplot_examples)

add_executable(geodesic geodesic.cpp)
target_link_libraries(geodesic morphplot_examples)

add_executable(vectorvis vectorvis.cpp)
target_link_libraries(vectorvis morphplot_examples)

add_executable(planevis planevis.cpp)
target_link_libraries(planevis morphplot_examples)

add_executable(obb_collisions obb_collisions.cpp)
target_link_libraries(obb_collisions morphplot_examples)

# Demo of sm::rungekutta4, the 4th order Runge-Kutta ODE solver
add_executable(rungekutta rungekutta.cpp)
target_link_libraries(rungekutta morphplot_examples)

# Note that for graph1, we DON'T use the static library morphplot_examples, just as a standalone example
add_executable(graph1 graph1.cpp)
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
add_executable(grid_simple grid_simple.cpp)
target_link_libraries(grid_simple morphplot_examples)

# grid_simple, but orthographic view is the default
add_executable(grid_ortho grid_simple.cpp)
target_compile_definitions(grid_ortho PUBLIC ORTHOGRAPHIC=1)
target_link_libraries(grid_ortho morphplot_examples)

# similar to grid_simple but with a random value for the pixel which highlight better the different perspective
# mplot::Grid is runtime-configured
add_executable(grid_simple_rand grid_simple_rand.cpp)
target_link_libraries(grid_simple_rand morphplot_examples)

# grid_simple_rand, but orthographic view is the default
add_executable(grid_ortho_rand grid_simple_rand.cpp)
target_compile_definitions(grid_ortho_rand PUBLIC ORTHOGRAPHIC=1)
target_link_libraries(grid_ortho_rand morphplot_examples)

add_executable(grid_image grid_image.cpp)
target_link_libraries(grid_image morphplot_examples)

add_executable(grid_border grid_border.cpp)
target_link_libraries(grid_border morphplot_examples)

add_executable(grid_border2 grid_border2.cpp)
target_link_libraries(grid_border2 morphplot_examples)

add_executable(grid_layout grid_layout.cpp)
set(GRID_LAYOUT_MODULES
  ${MPLOT_MATHS_CORE_MODULES}
  ${SM_GRID_MODULES}
)
list(REMOVE_DUPLICATES GRID_LAYOUT_MODULES)
target_sources(grid_layout PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${GRID_LAYOUT_MODULES}
)

if(NOT APPLE)
  # Instancing also not available on Apple (limited to OpenGL 4.1)
  add_executable(breadcrumbs breadcrumbs.cpp)
  target_link_libraries(breadcrumbs morphplot_examples)
endif()

add_executable(showcase showcase.cpp)
target_link_libraries(showcase morphplot_examples)

add_executable(hexgrid hexgrid.cpp)
target_link_libraries(hexgrid morphplot_examples)

add_executable(hexgrid_single hexgrid_single.cpp)
target_link_libraries(hexgrid_single morphplot_examples)

add_executable(hexgrid_draw_ellipse hexgrid_draw_ellipse.cpp)
target_link_libraries(hexgrid_draw_ellipse morphplot_examples)

add_executable(hexgrid_boundary hexgrid_boundary.cpp)
target_link_libraries(hexgrid_boundary morphplot_examples)

add_executable(hexgrid_fft hexgrid_fft.cpp)
target_link_libraries(hexgrid_fft morphplot_examples)

add_executable(hexgrid_transforms hexgrid_transforms.cpp)
target_link_libraries(hexgrid_transforms morphplot_examples)

add_executable(frames frames.cpp)
target_link_libraries(frames morphplot_examples)

add_executable(model_crawler model_crawler.cpp)
target_link_libraries(model_crawler morphplot_examples)

# Basic mplot::Visual class example
add_executable(visual visual.cpp)
target_link_libraries(visual morphplot_examples)

add_executable(rosenbrock rosenbrock.cpp)
target_compile_definitions(rosenbrock PUBLIC FLT=float)
target_link_libraries(rosenbrock morphplot_examples)

add_executable(rosenbrock_asa rosenbrock_asa.cpp)
target_compile_definitions(rosenbrock_asa PUBLIC FLT=float VISUALISE)
target_link_libraries(rosenbrock_asa morphplot_examples)

add_executable(convolve_rect convolve_rect.cpp)
target_link_libraries(convolve_rect morphplot_examples)

add_executable(cartgrid cartgrid.cpp)
target_link_libraries(cartgrid morphplot_examples)

# Repeated removal and re-addition of VisualModels to check memory stability
add_executable(cartgrid_colourbar_repeat cartgrid_colourbar_repeat.cpp)
target_link_libraries(cartgrid_colourbar_repeat morphplot_examples)

add_executable(convolve convolve.cpp)
target_link_libraries(convolve morphplot_examples)

# Plots a surface, counts (and shows) the frames per second
add_executable(fps fps.cpp)
if(OpenMP_CXX_FOUND)
  target_compile_options(fps PRIVATE "${OpenMP_CXX_FLAGS}")
  target_link_libraries(fps OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(fps morphplot_examples)
endif()

add_executable(fps_with_profiler fps_with_profiler.cpp)
if(OpenMP_CXX_FOUND)
  target_compile_options(fps_with_profiler PRIVATE "${OpenMP_CXX_FLAGS}")
  target_link_libraries(fps_with_profiler OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(fps_with_profiler morphplot_examples)
endif()

# Adaptive Simulated Annealing algo on a made up objective
add_executable(anneal_asa anneal_asa.cpp)
target_compile_definitions(anneal_asa PUBLIC VISUALISE)
target_link_libraries(anneal_asa morphplot_examples)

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
add_executable(anneal_boha anneal_asa.cpp)
target_compile_definitions(anneal_boha PUBLIC USE_BOHACHEVSKY_FUNCTION VISUALISE)
target_link_libraries(anneal_boha morphplot_examples)

# Like HexGrid::resampleImage, this one uses an omp call that only works on Mac with
# libomp, so avoid compiling this example on a Mac.
if(NOT APPLE)
  add_executable(grid_resampled_image grid_resampled_image.cpp)
  if(OpenMP_CXX_FOUND)
    target_link_libraries(grid_resampled_image OpenMP::OpenMP_CXX morphplot_examples)
  else()
    target_link_libraries(grid_resampled_image morphplot_examples)
  endif()
endif()

add_executable(unicode_coordaxes unicode_coordaxes.cpp)
target_link_libraries(unicode_coordaxes morphplot_examples)

add_executable(colourbar colourbar.cpp)
target_link_libraries(colourbar morphplot_examples)

add_executable(colourbar_interactive colourbar_interactive.cpp)
target_link_libraries(colourbar_interactive morphplot_examples)

add_executable(scatter_hex_mercator scatter_hex_mercator.cpp)
target_link_libraries(scatter_hex_mercator morphplot_examples)

add_executable(graph_coords graph_coords.cpp)
target_link_libraries(graph_coords morphplot_examples)

add_executable(graph_twinax graph_twinax.cpp)
target_link_libraries(graph_twinax morphplot_examples)

add_executable(graph_spline graph_spline.cpp)
target_link_libraries(graph_spline morphplot_examples)

add_executable(graph_incoming_data graph_incoming_data.cpp)
target_link_libraries(graph_incoming_data morphplot_examples)

add_executable(graph_incoming_data_rescale graph_incoming_data_rescale.cpp)
target_link_libraries(graph_incoming_data_rescale morphplot_examples)

add_executable(graph_line graph_line.cpp)
target_link_libraries(graph_line morphplot_examples)

add_executable(graph_line_xcross graph_line_xcross.cpp)
target_link_libraries(graph_line_xcross morphplot_examples)

add_executable(graph_histo graph_histo.cpp)
target_link_libraries(graph_histo morphplot_examples)

add_executable(graph_distributions graph_distributions.cpp)
target_link_libraries(graph_distributions morphplot_examples)

add_executable(graph_dynamic_x2 graph_dynamic_x2.cpp)
target_link_libraries(graph_dynamic_x2 morphplot_examples)

add_executable(graph_fouraxes graph_fouraxes.cpp)
target_link_libraries(graph_fouraxes morphplot_examples)

add_executable(graph_rightaxis graph_rightaxis.cpp)
target_link_libraries(graph_rightaxis morphplot_examples)

add_executable(graph_dynamic_sine graph_dynamic_sine.cpp)
target_link_libraries(graph_dynamic_sine morphplot_examples)

add_executable(graph_dynamic_sine_rescale graph_dynamic_sine_rescale.cpp)
target_link_libraries(graph_dynamic_sine_rescale morphplot_examples)

add_executable(graph_change_xaxis graph_change_xaxis.cpp)
target_link_libraries(graph_change_xaxis morphplot_examples)

add_executable(graph_bar graph_bar.cpp)
target_link_libraries(graph_bar morphplot_examples)

add_executable(graph_logist graph_logist.cpp)
target_link_libraries(graph_logist morphplot_examples)

add_executable(graph_randomwalk graph_randomwalk.cpp)
target_sources(graph_randomwalk PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES
  ${PROJECT_SOURCE_DIR}/maths/sm/random_walk.cppm
)
target_link_libraries(graph_randomwalk morphplot_examples)

add_executable(linregr linregr.cpp)
target_link_libraries(linregr morphplot_examples)

add_executable(randvec randvec.cpp)
target_link_libraries(randvec morphplot_examples)

##### End graph examples

add_executable(cone cone.cpp)
target_link_libraries(cone morphplot_examples)

add_executable(ring ring.cpp)
target_link_libraries(ring morphplot_examples)

add_executable(pointrows pointrows.cpp)
target_link_libraries(pointrows morphplot_examples)

add_executable(pointrows_mesh pointrows.cpp)
target_compile_definitions(pointrows_mesh PUBLIC MESH=1)
target_link_libraries(pointrows_mesh morphplot_examples)

add_executable(txt txt.cpp)
target_link_libraries(txt morphplot_examples)

add_executable(tri tri.cpp)
target_link_libraries(tri morphplot_examples)

add_executable(geodesic_ce geodesic_ce.cpp)
target_sources(geodesic_ce PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${PROJECT_SOURCE_DIR}/mplot/GeodesicVisualCE.cppm
)
target_link_libraries(geodesic_ce morphplot_examples)

add_executable(quads quads.cpp)
target_link_libraries(quads morphplot_examples)

add_executable(quadsmesh quads.cpp)
target_compile_definitions(quadsmesh PUBLIC MESH=1)
target_link_libraries(quadsmesh morphplot_examples)

add_executable(hexgrid_image hexgrid_image.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(hexgrid_image morphplot_examples)
endif()

add_executable(hexgrid_image_fft hexgrid_image_fft.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_fft OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(hexgrid_image_fft morphplot_examples)
endif()

add_executable(hexgrid_image_mask hexgrid_image_mask.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_mask OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(hexgrid_image_mask morphplot_examples)
endif()

add_executable(hexgrid_image_rect hexgrid_image_rect.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_rect OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(hexgrid_image_rect morphplot_examples)
endif()

add_executable(hexgrid_image_onsphere hexgrid_image_onsphere.cpp)
if(OpenMP_CXX_FOUND)
  target_link_libraries(hexgrid_image_onsphere OpenMP::OpenMP_CXX morphplot_examples)
else()
  target_link_libraries(hexgrid_image_onsphere morphplot_examples)
endif()

add_executable(helloversion helloversion.cpp)
target_link_libraries(helloversion morphplot_examples)

add_executable(myvisual myvisual.cpp)
target_link_libraries(myvisual morphplot_examples)

add_executable(grid_flat_dynamic grid_flat_dynamic.cpp)
target_link_libraries(grid_flat_dynamic morphplot_examples)

add_executable(colourmap_test colourmap_test.cpp)
target_link_libraries(colourmap_test morphplot_examples)

add_executable(colourmap_browser colourmap_browser.cpp)
target_link_libraries(colourmap_browser morphplot_examples)

add_executable(hsvwheel hsvwheel.cpp)
target_link_libraries(hsvwheel morphplot_examples)

add_executable(cyclic_colour cyclic_colour.cpp)
target_link_libraries(cyclic_colour morphplot_examples)

add_executable(colourmaps_desaturating colourmaps_desaturating.cpp)
target_link_libraries(colourmaps_desaturating morphplot_examples)

add_executable(colourmaps_other colourmaps_other.cpp)
target_link_libraries(colourmaps_other morphplot_examples)

add_executable(colourmaps_crameri colourmaps_crameri.cpp)
target_link_libraries(colourmaps_crameri morphplot_examples)

add_executable(colourmaps_cet colourmaps_cet.cpp)
target_link_libraries(colourmaps_cet morphplot_examples)

add_executable(colourmaps_lenthe colourmaps_lenthe.cpp)
target_link_libraries(colourmaps_lenthe morphplot_examples)

add_executable(colourmaps_matplotlib colourmaps_matplotlib.cpp)
target_link_libraries(colourmaps_matplotlib morphplot_examples)

add_executable(colourmaps_mono colourmaps_mono.cpp)
target_link_libraries(colourmaps_mono morphplot_examples)

add_executable(colourmaps_hsv1d colourmaps_hsv1d.cpp)
target_link_libraries(colourmaps_hsv1d morphplot_examples)

add_executable(logisticmap logisticmap.cpp)
target_link_libraries(logisticmap morphplot_examples)

add_executable(quiver quiver.cpp)
target_link_libraries(quiver morphplot_examples)

add_executable(rotating_models rotating_models.cpp)
target_link_libraries(rotating_models morphplot_examples)

add_executable(scatter scatter.cpp)
target_link_libraries(scatter morphplot_examples)

add_executable(scatter_ico scatter_ico.cpp)
target_link_libraries(scatter_ico morphplot_examples)

add_executable(scatter_geodesic scatter_geodesic.cpp)
target_link_libraries(scatter_geodesic morphplot_examples)

# Instancing also not available on Apple (limited to OpenGL 4.1)
if(NOT APPLE)
  add_executable(scatter_instanced scatter_instanced.cpp)
  target_link_libraries(scatter_instanced morphplot_examples)
endif()

add_executable(scatter_dynamic scatter_dynamic.cpp)
target_link_libraries(scatter_dynamic morphplot_examples)

add_executable(duochrome duochrome.cpp)
target_link_libraries(duochrome morphplot_examples)

add_executable(twowindows twowindows.cpp)
target_link_libraries(twowindows morphplot_examples)

add_executable(twowindows_mutex twowindows_mutex.cpp)
target_link_libraries(twowindows_mutex morphplot_examples)

add_executable(threewindows threewindows.cpp)
target_link_libraries(threewindows morphplot_examples)

add_executable(rod_pan rod_pan.cpp)
target_link_libraries(rod_pan morphplot_examples)

add_executable(grating grating.cpp)
target_link_libraries(grating morphplot_examples)

add_executable(sphere sphere.cpp)
target_link_libraries(sphere morphplot_examples)

add_executable(icosahedron icosahedron.cpp)
target_link_libraries(icosahedron morphplot_examples)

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
target_sources(testce PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}
  FILES ${TESTCE_MODULES}
)

add_executable(geodesic_with_normals geodesic_with_normals.cpp)
target_link_libraries(geodesic_with_normals morphplot_examples)

add_executable(draw_triangles draw_triangles.cpp)
target_link_libraries(draw_triangles morphplot_examples)

add_executable(draw_triangles_intersections draw_triangles_intersections.cpp)
target_link_libraries(draw_triangles_intersections morphplot_examples)

# GCC 15.2 can fail to link these voronoi targets with an internal
# compiler error. I think it's related to the linking of memset() in
# sm/jc_voronoi.cppm. It does not always occur with GCC 15.2; a
# from-source version, correctly linked is OK but the GCC 15.2
# packaged on Ubuntu is not, so these targets are masked for now.
if(NOT (CMAKE_CXX_COMPILER_ID MATCHES GNU AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 15.3))
  add_executable(voronoi_random voronoi_random.cpp)
  target_link_libraries(voronoi_random morphplot_examples)

  add_executable(voronoi_random_orbit voronoi_random_orbit.cpp)
  target_link_libraries(voronoi_random_orbit morphplot_examples)

  add_executable(voronoi_boundary voronoi_boundary.cpp)
  target_link_libraries(voronoi_boundary morphplot_examples)

  add_executable(voronoi_rectangular voronoi_rectangular.cpp)
  target_link_libraries(voronoi_rectangular morphplot_examples)

  add_executable(voronoi_vectordata voronoi_vectordata.cpp)
  target_link_libraries(voronoi_vectordata morphplot_examples)

  add_executable(voronoi_function voronoi_function.cpp)
  target_link_libraries(voronoi_function morphplot_examples)

  add_executable(voronoi_function_flat voronoi_function_flat.cpp)
  target_link_libraries(voronoi_function_flat morphplot_examples)

  add_executable(voronoi_delaunay voronoi_delaunay.cpp)
  target_link_libraries(voronoi_delaunay morphplot_examples)

  add_executable(voronoi_fixed voronoi_fixed.cpp)
  target_link_libraries(voronoi_fixed morphplot_examples)

  add_executable(voronoi_fixed_xz voronoi_fixed_xz.cpp)
  target_link_libraries(voronoi_fixed_xz morphplot_examples)

  add_executable(voronoi_fixed_nearlyz voronoi_fixed_nearlyz.cpp)
  target_link_libraries(voronoi_fixed_nearlyz morphplot_examples)

  add_executable(healpix healpix.cpp)
  target_link_libraries(healpix morphplot_examples)
endif()

add_executable(rectangle rectangle.cpp)
target_link_libraries(rectangle morphplot_examples)

add_executable(rhombo rhombo.cpp)
target_link_libraries(rhombo morphplot_examples)

add_executable(rhombo_scene rhombo_scene.cpp)
target_link_libraries(rhombo_scene morphplot_examples)

add_executable(rhombo_scene2 rhombo_scene2.cpp)
target_link_libraries(rhombo_scene2 morphplot_examples)

add_executable(cube cube.cpp)
target_link_libraries(cube morphplot_examples)

# Eigen finding is not reliable on Github Mac OS runners
if(NOT APPLE)
  if(Eigen3_FOUND)
    add_executable(cubetrans cubetrans.cpp)
    target_include_directories (cubetrans BEFORE PRIVATE ${EIGEN3_INCLUDE_DIR})
    target_link_libraries(cubetrans morphplot_examples)
  endif(Eigen3_FOUND)
endif()

add_executable(cubetrans2 cubetrans2.cpp)
target_link_libraries(cubetrans2 morphplot_examples)

# Demo of sm::math's bootstrap implementation
add_executable(bootstrap bootstrap.cpp)
target_link_libraries(bootstrap morphplot_examples)

add_executable(vvec_convolve vvec_convolve.cpp)
target_link_libraries(vvec_convolve morphplot_examples)

add_executable(vvec_gauss vvec_gauss.cpp)
target_link_libraries(vvec_gauss morphplot_examples)

add_executable(vvec_rgb_gaussians vvec_rgb_gaussians.cpp)
target_link_libraries(vvec_rgb_gaussians morphplot_examples)

add_executable(vvec_smoothgauss vvec_smoothgauss.cpp)
target_link_libraries(vvec_smoothgauss morphplot_examples)

add_executable(quit_callback quit_callback.cpp)
target_link_libraries(quit_callback morphplot_examples)

add_executable(izhikevich izhikevich.cpp)
target_link_libraries(izhikevich morphplot_examples)

add_executable(bools bools.cpp)
target_link_libraries(bools morphplot_examples)

add_executable(izhikevich_alt izhikevich_alt.cpp)
target_link_libraries(izhikevich_alt morphplot_examples)

add_executable(curvytelly curvytelly.cpp)
target_link_libraries(curvytelly morphplot_examples)

add_executable(curvytelly_pipe curvytelly_pipe.cpp)
target_link_libraries(curvytelly_pipe morphplot_examples)

add_executable(curvytelly_chequered_pipe curvytelly_chequered_pipe.cpp)
target_link_libraries(curvytelly_chequered_pipe morphplot_examples)

add_executable(lighting_test lighting_test.cpp)
target_link_libraries(lighting_test morphplot_examples)

add_executable(lines lines.cpp)
target_link_libraries(lines morphplot_examples)

add_executable(line line.cpp)
target_link_libraries(line morphplot_examples)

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

add_executable(coordarrows coordarrows.cpp)
target_link_libraries(coordarrows morphplot_examples)

add_executable(sph_to_cart sph_to_cart.cpp)
target_link_libraries(sph_to_cart morphplot_examples)

add_executable(polar polar.cpp)
target_link_libraries(polar morphplot_examples)

add_executable(zernike_radial zernike_radial.cpp)
target_link_libraries(zernike_radial morphplot_examples)

add_executable(zernike zernike.cpp)
target_link_libraries(zernike morphplot_examples)

add_executable(vonmises vonmises.cpp)
target_link_libraries(vonmises morphplot_examples)

add_executable(trace_boundary trace_boundary.cpp)
target_link_libraries(trace_boundary morphplot_examples)

add_executable(ellipse_pca ellipse_pca.cpp)
target_link_libraries(ellipse_pca morphplot_examples)

if (0) # During development

  # Examples showing how to use morphplot with Qt. Compiled only if
  # find_package found Qt5
  if(Qt5_FOUND)
    add_subdirectory(qt)
  endif()

  # Disabled as haven't figured out a GL multi-context scheme for wx windows
  #if(wxWidgets_FOUND)
  #  add_subdirectory(wx)
  #endif()

  if (OpenGL_EGL_FOUND)
    add_subdirectory(pi)
  endif()

  # Screenshots used in the documentation/reference website
  if(BUILD_DOC_SCREENSHOTS)
    add_subdirectory(docs)
  endif()

endif(0)
