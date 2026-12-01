/*
 * Visualize a rectangle
 */
#include <memory>
#include <iostream>

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

import mplot.rectanglevisual;

int main()
{
    int rtn = -1;
    mplot::Visual v(1024, 768, "RectangleVisual");

    try {
        sm::vec<float, 3> offset = { 0.0f, 0.0f, 0.0f };
        sm::vec<float, 2> dims = { 0.4f, 2.0f };
        float angle = 0.0f;
        auto rv = std::make_unique<mplot::RectangleVisual<>> (offset, dims, angle, mplot::colour::maroon);
        rv->set_parent (v.get_id());
        rv->finalize();
        v.addVisualModel (rv);

        v.keepOpen();

    } catch (const std::exception& e) {
        std::cerr << "Caught exception: " << e.what() << std::endl;
        rtn = -1;
    }

    return rtn;
}
