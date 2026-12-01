/*
 * Visualize a CoordArrows VisualModel
 */
#include <memory>
#include <iostream>

// The core provides mplot::CoordArrows, the only VisualModel not called "SomethingVisual"
#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

import sm.vec;

int main()
{
    mplot::Visual v(1024, 768, "Coordinate Arrows");
    v.showCoordArrows (true); // Shows the 'scene' coordarrows, that you get in every mplot::Visual
    v.lightingEffects(true);
    // You can update the coord arrows lengths and thickness scaling factor for the main CoordArrows
    // if you want to. This updates to the defaults, and so is what you'd get if you left the call
    // out:
    v.updateCoordLengths ({ 0.1f, 0.1f, 0.1f }, 1.0f);
    // This alternative makes the coordinate arrows longer:
    // v.updateCoordLengths ({ 0.2f, 0.2f, 0.2f }, 1.0f);

    // An extra CoordArrows model, with defaults
    sm::vec<float> offset = {};
    auto cavm = std::make_unique<mplot::CoordArrows<>> (offset);
    cavm->set_parent (v.get_id());
    cavm->finalize();
    v.addVisualModel (cavm);

    // I define some unit vectors here, because it makes the calls to CoordArrows::init easy to
    // read, but you can also use sm::vec<float>::ux(), etc to get static, constexpr unit vectors
    constexpr sm::vec<float> ux = {1,0,0};
    constexpr sm::vec<float> uy = {0,1,0};
    constexpr sm::vec<float> uz = {0,0,1};

    // An CoordArrows model, with non-defaults
    offset[0] += 1.5f;
    cavm = std::make_unique<mplot::CoordArrows<>> (offset);
    cavm->set_parent (v.get_id());
    cavm->init (ux, uy, -uz);

    cavm->lengths = sm::vec<float>{1,1,1}; // this is the default already
    cavm->thickness = 0.9f;
    cavm->em = 0.08f;
    // or: cavn->init (sm::vec<float>{1,1,1}, 0.9f, 0.08f);

    cavm->z_label = "-Z";

    cavm->finalize();
    v.addVisualModel (cavm);

    // One more, for good measure
    offset[0] += 1.5f;
    cavm = std::make_unique<mplot::CoordArrows<>> (offset);
    cavm->set_parent (v.get_id());
    cavm->init (ux, uz, uy);
    cavm->init (sm::vec<float>{1,1,0.5}, 1.5f, 0.13f);
    cavm->x_label = "X'";
    cavm->y_label = "Y'";
    cavm->z_label = "Z'";
    cavm->finalize();
    v.addVisualModel (cavm);

    v.keepOpen();
}
