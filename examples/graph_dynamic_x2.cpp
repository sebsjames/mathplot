/*
 * Visualize a graph
 */

#include <memory>
#include <iostream>
#include <deque>
#include <algorithm>

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif
import mplot.graphvisual;

int main()
{
    namespace uc = mplot::unicode;

    int rtn = -1;

    mplot::Visual v(1024, 768, "Graph");
    v.zNear = 0.001;
    v.showCoordArrows (true);
    v.backgroundWhite();
    v.lightingEffects();

    // Optionally (at compile time) change the range of the axes:
    static constexpr bool change_axes_range = false;

    // Optionally (compile time) modify the features of the graph by first creating a DatasetStyle object
    static constexpr bool modify_graph_features = false;

    // Optionally set up the axes with line width, etc
    static constexpr bool setup_axes = true;

    try {
        sm::vvec<float> _absc =  {-.5, -.4, -.3, -.2, -.1, 0, .1, .2, .3, .4, .5, .6, .7, .8};
        sm::vvec<float> data = _absc.pow(3);
        std::deque<float> absc (_absc.size());
        std::copy (_absc.begin(), _absc.end(), absc.begin());
        auto gvup = std::make_unique<mplot::GraphVisual<float>> (sm::vec<float, 3>{0.0f});
        gvup->set_parent (v.get_id());

        // Here, we change the size of the graph and range of the axes (this is optional
        gvup->setsize (1.33, 1);

        if constexpr (change_axes_range) {
            gvup->setlimits (0,1.4,0,1.4);
        }

        if constexpr (modify_graph_features) {
            mplot::DatasetStyle ds;
            ds.linewidth = 0.005;
            ds.linecolour = {1.0, 0.0, 0.0};
            ds.markerstyle = mplot::markerstyle::triangle;
            ds.markersize = 0.02;
            ds.markercolour = {0.0, 0.0, 1.0};
            ds.markergap = 0.02;
            // For each dataset added there should be a set of 'datastyles' - linestyle, markerstyle, etc
            gvup->setdata (absc, data, ds);
            ds.markerstyle = mplot::markerstyle::square;
            ds.setcolour ({0.0, 1.0, 0.0});
            gvup->setdata (absc, _absc.pow(4), ds);
        } else {
            gvup->policy = mplot::stylepolicy::allcolour; // markers, lines, both, allcolour
            // The code here demonstrates how to include unicode characters (ss2 is "superscript 2")
            gvup->setdata (absc, absc, "y=x");
            gvup->setdata (absc, _absc.pow(2)+0.05f, "y=x" + uc::toUtf8(uc::ss2));
            gvup->setdata (absc, _absc.pow(3)+0.1f, "y=x" + uc::toUtf8(uc::ss3));
            gvup->setdata (absc, _absc.pow(4)+0.15f, "y=x" + uc::toUtf8(uc::ss4));
            gvup->setdata (absc, _absc.pow(5)+0.2f, "y=x" + uc::toUtf8(uc::ss5));
        }

        if constexpr (setup_axes) {
            gvup->axiscolour = {0.5, 0.5, 0.5};
            gvup->axislinewidth = 0.01f;
            gvup->axisstyle = mplot::axisstyle::box;
            gvup->setthickness (0.001f);
        }

        gvup->finalize();

        // Add the GraphVisual (as a VisualModel*)
        auto gv = v.addVisualModel (gvup);

        float addn = 0.0f;
        size_t rcount = 0;
        v.render();
        while (v.readyToFinish() == false) {
            v.waitevents (0.018);
            // Demonstrates how to test that the pointer gv is valid:
            if ((rcount++)%20 == 0 && v.validVisualModel (gv) != nullptr) {
                gv->update (absc, _absc.pow(2)*addn, 1);
                addn += 0.2f;
            }
            // want gv->update (datasets); // to update all at once. THEN I'm done.
            v.render();
        }

    } catch (const std::exception& e) {
        std::cerr << "Caught exception: " << e.what() << std::endl;
        rtn = -1;
    }

    return rtn;
}
