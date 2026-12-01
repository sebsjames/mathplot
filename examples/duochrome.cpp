/*
 * Visualize a scatter of spheres with the duochrome colour map
 */
#include <memory>
#include <iostream>
#include <cmath>
#include <vector>

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

import mplot.scattervisual;

int main()
{
    int rtn = -1;

    mplot::Visual v(1024, 768, "ScatterVisual with duochrome colourmap");
    v.zNear = 0.001f;

    static constexpr int slen = 20;
    static constexpr int half_slen = slen/2;

    sm::vec<float, 3> offset = { 0.0, 0.0, 0.0 };
    sm::scale<float> scale;
    scale.set_params (1.0, 0.0);

    std::vector<sm::vec<float, 3>> points(slen*slen);
    std::vector<sm::vec<float, 3>> vecdata(slen*slen);
    std::vector<float> data(slen*slen);
    size_t k = 0;
    for (int i = -half_slen; i < half_slen; ++i) {
        for (int j = -half_slen; j < half_slen; ++j) {
            float x = 0.1f * i;
            float y = 0.1f * j;
            // z is some function of x, y
            float z = 0;//x * std::exp(-(x*x) - (y*y));
            points[k] = {x, y, z};
            data[k] = z;
            k++;
        }
    }

    auto sv = std::make_unique<mplot::ScatterVisual<float>> (offset);
    sv->set_parent (v.get_id());
    sv->setDataCoords (&points);
    sv->setScalarData (&data);
    // Set the vector data to the coordinates - we'll visualize duochrome based on x and y
    sv->setVectorData (&points);
    sv->radiusFixed = 0.035f;
    sv->colourScale = scale;
#if 1
    sv->cm.setType (mplot::ColourMapType::Duochrome);
    sv->cm.setHueGB();
#else
    // You can alternatively use a 1D colour map like Plasma with the map set to "act 2D"
    // This varies the hue and saturation along the two axes.
    sv->cm.setType (mplot::ColourMapType::Plasma);
    sv->cm.set_act_2d (true);
#endif
    sv->finalize();
    v.addVisualModel (sv);

    v.keepOpen();

    return rtn;
}
