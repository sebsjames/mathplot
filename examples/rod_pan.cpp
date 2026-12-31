/*
 * Visualize a Rod
 */
#include <memory>
#include <array>
#include <iostream>
#include <stdexcept>

import mplot.visual;
import mplot.colourmap;
import mplot.rodvisual;

int main()
{
    int rtn = 0;

    mplot::Visual v(1024, 768, "Visualization");
    v.zNear = 0.001;
    v.showCoordArrows (true);
    v.coordArrowsInScene (true);
    // For a white background:
    v.backgroundWhite();
    // Switch on a mix of diffuse/ambient lighting
    v.lightingEffects(true);

    try {
        sm::vec<float, 3> offset = {};

        sm::vec<float, 3> start = {};
        sm::vec<float, 3> end = { 0.25f };

        std::array<float, 3> colour1 = { 1.0f, 0.0f, 0.0f };
        std::array<float, 3> colour2 = { 0.0f, 0.9f, 0.4f };

        std::unique_ptr<mplot::VisualModel<>> rvm = std::make_unique<mplot::RodVisual<>> (offset, start, end, 0.1f, colour1, colour2);
        rvm->set_parent (v.get_id());
        rvm->finalize();
        v.addVisualModel (rvm);

        sm::vec<float, 3> start2 = { -0.1f, 0.2f, 0.6f };
        sm::vec<float, 3> end2 = { 0.2f, 0.4f, 0.6f };
        // You can reuse the unique_ptr rvm, once you've transferred ownership with v.addVisualModel (rvm)
        rvm = std::make_unique<mplot::RodVisual<>>(offset, start2, end2, 0.05f, colour2);
        rvm->set_parent (v.get_id());
        rvm->finalize();
        v.addVisualModel (rvm);

        while (v.readyToFinish() == false) {
            v.waitevents (0.001);
            v.rotate_scene (sm::vec<float>::uy(), sm::mathconst<float>::two_pi / (9 * 360));
            v.render();
        }

    } catch (const std::exception& e) {
        std::cerr << "Caught exception: " << e.what() << std::endl;
        rtn = -1;
    }

    return rtn;
}
