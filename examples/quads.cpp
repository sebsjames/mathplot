/*
 * Visualize a test surface
 */
#include <iostream>
#include <array>
#include <vector>
#include <stdexcept>
#include <memory>

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

import sm.scale;
import sm.vec;

import mplot.quadsvisual;
import mplot.quadsmeshvisual;

int main()
{
    int rtn = -1;

    mplot::Visual v(1024, 768, "Visualization");
    v.zNear = 0.001;
    v.showCoordArrows (true);
    v.lightingEffects (true);

    try {
        sm::vec<float, 3> offset = { 0.0, 0.0, 0.0 };
        sm::scale<float> scale1;
        scale1.set_params (1.0, 0.0);

        std::vector<std::array<float, 12>> surfBoxes;

        std::array<float,12> box1 = { 0,0,0,
                                      0.5,1,0.5,
                                      1.5,1,0.5,
                                      2,0,0 };

        std::array<float,12> box2 = { 0.5,1,0.5,
                                      0,2,0,
                                      2,2,0,
                                      1.5,1,0.5 };

        std::array<float,12> box3 = { 4,0,0,
                                      3.5,1,0.5,
                                      5,1,0.5,
                                      4.5,0,0 };

        std::array<float,12> box4 = { 3.5,1,0.5,
                                      4,2,0,
                                      4.5,2,0,
                                      5,1,0.5};

        surfBoxes.push_back (box1);
        surfBoxes.push_back (box2);
        surfBoxes.push_back (box3);
        surfBoxes.push_back (box4);

        std::vector<float> data = {0.1, 0.2, 0.5, 0.95};

#ifdef MESH
        auto qmv = std::make_unique<mplot::QuadsMeshVisual<float>> (&surfBoxes, offset, &data, scale1, mplot::ColourMapType::Plasma);
        qmv->set_parent (v.get_id());
        qmv->finalize();
        v.addVisualModel (qmv);
#else
        auto qv = std::make_unique<mplot::QuadsVisual<float>> (&surfBoxes, offset, &data, scale1, mplot::ColourMapType::Monochrome);
        qv->set_parent (v.get_id());
        qv->finalize();
        v.addVisualModel (qv);
#endif
        v.keepOpen();

    } catch (const std::exception& e) {
        std::cerr << "Caught exception: " << e.what() << std::endl;
        rtn = -1;
    }

    return rtn;
}
