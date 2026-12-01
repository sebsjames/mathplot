module;

#include <cstdint>
#include <array>

#ifndef MPLOT_COMPILE_CORE_AS_MODULES
# include <mplot/VisualModel.hpp>
#endif

export module mplot.ringvisual;

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visualmodel;
#endif
import sm.vec;

export namespace mplot
{
    // A simple ring class that uses the primitive VisualModel::computeRing
    template <std::int32_t glver = mplot::gl::version_4_1>
    struct RingVisual : public mplot::VisualModel<glver>
    {
        RingVisual(const sm::vec<float> _offset) : mplot::VisualModel<glver>::VisualModel (_offset) {}

        void initializeVertices()
        {
            this->computeRing (this->locn, this->clr, this->radius, this->thickness, this->segments);
        }

        std::array<float, 3> clr = mplot::colour::goldenrod;
        sm::vec<float, 3> locn = { 0.0f };
        float radius = 1.0f;
        float thickness = 0.2f;
        std::int32_t segments = 80;
    };
} // namespace
