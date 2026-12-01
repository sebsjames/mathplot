/*
 * This example generates a number (n_points) of random (but bounded) coordinates and
 * uses the VoronoiVisual to display the coordinates as a map, with the order of
 * random-choice being used to colourize the Voronoi cells.
 *
 * Test harness for drawing an arbitrary boundary around the Voronoi region
 *
 * Author Seb James
 * Date 2026
 */
#include <memory>
#include <string>
#include <vector>

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

import sm.random;
import mplot.colourmap;
import mplot.voronoivisual;

int main (int argc, char** argv)
{
    int rtn = -1;

    float border_width = 0.2f;
    unsigned int n_points = 80;
    int domshape = 0; // 0 for rectangular, 1 for circ, 2 for ellipse, 3 for traced

    if (argc > 1) { domshape = std::stoi (argv[1]); }
    if (argc > 2) { border_width = std::stof (argv[2]); }
    if (argc > 3) { n_points = std::stoi (argv[3]); }

    mplot::Visual v(1024, 768, "VoronoiVisual");

    sm::rand_uniform<float> rngxy(-0.8f, 0.8f, n_points);
    sm::rand_uniform<float> rngz(0.8f, 1.0f, n_points);

    // make n_points random coordinates
    std::vector<sm::vec<float>> points(n_points);
    std::vector<float> data(n_points);

    for (unsigned int i = 0; i < n_points; ++i) {
        points[i] = { rngxy.get(), rngxy.get(), rngz.get() };
        data[i] = static_cast<float>(i) / n_points;
    }

    mplot::ColourMapType cmap_t = mplot::ColourMapType::Plasma;

    sm::vec<float, 3> offset = { 0.0f };
    auto vorv = std::make_unique<mplot::VoronoiVisual<float>> (offset);
    vorv->set_parent (v.get_id());
    vorv->show_voronoi2d = true; // true to show the 2D voronoi edges
    vorv->debug_dataCoords = true; // true to show coordinate spheres

    // traced, circular, ellipsoid, rectangular:
    if (domshape == 1) {
        vorv->dom_shape = mplot::VoronoiVisual<float>::domain_shape::circular;
    } else if (domshape == 2) {
        vorv->dom_shape = mplot::VoronoiVisual<float>::domain_shape::ellipsoid;
    } else if (domshape == 3) {
        vorv->dom_shape = mplot::VoronoiVisual<float>::domain_shape::traced;
    } else {
        vorv->dom_shape = mplot::VoronoiVisual<float>::domain_shape::rectangular;
    }
    // A border to add to our domain boundary
    vorv->border_width = border_width;
    // Some domain shapes need to know a number of points:
    vorv->num_boundary_points = 12;

    vorv->cm.setType (cmap_t);
    vorv->setDataCoords (&points);
    vorv->setScalarData (&data);
    vorv->finalize();
    v.addVisualModel (vorv);

    v.keepOpen();

    return rtn;
}
