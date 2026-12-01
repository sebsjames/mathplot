/*
 * You just want a sphere visual model? Here it is.
 */
module;

#include <cstdint>
#include <array>

#ifndef MPLOT_COMPILE_CORE_AS_MODULES
# include <mplot/VisualModel.hpp>
#endif

export module mplot.spherevisual;

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visualmodel;
#endif

export import sm.vec;

export namespace mplot
{
    //! This class creates the vertices for a simple sphere in a 3D scene.
    template<std::int32_t glver = mplot::gl::version_4_1>
    class SphereVisual : public VisualModel<glver>
    {
    public:
        SphereVisual() {}

        //! Initialise with offset, radius and a single colour.
        SphereVisual(const sm::vec<float, 3> _offset, const float _radius, const std::array<float, 3> _col)
        {
            this->init (_offset, _radius, _col);
        }

        ~SphereVisual () {}

        void init (const sm::vec<float, 3> _offset, const float _radius, const std::array<float, 3> _col)
        {
            this->viewmatrix.translate (_offset);
            this->radius = _radius;
            this->sphere_colour = _col;
        }

        void initializeVertices()
        {
            this->computeSphere ({0,0,0}, this->sphere_colour, this->radius);
        }

        //! The radius of the sphere
        float radius = 1.0f;
        //! The colour of the sphere
        std::array<float, 3> sphere_colour = {1.0f, 0.0f, 0.0f};
    };

} // namespace mplot
