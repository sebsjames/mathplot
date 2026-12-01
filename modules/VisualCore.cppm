module;

#include <complex> // Hack to prevent conflicting declaration error with GCC. std::complex is
                   // included by VisualDataModel.hpp and also by Visual.hpp
#include <mplot/VisualOwnable.hpp>
#include <mplot/VisualModel.hpp>
#include <mplot/VisualDataModel.hpp>
#include <mplot/VisualResources.hpp>
#include <mplot/VisualTextModel.hpp>
#include <mplot/CoordArrows.hpp>

export module mplot.visualcore;

// Originally exported by VisualOwnable
export import mplot.version;

// Originally exported by VisualModel
export import mplot.gl.version;
export import mplot.colour;
export import mplot.textgeometry;
export import mplot.textfeatures;

// Originally exported by VisualTextmodel
export import mplot.unicode;
export import mplot.visualface;

export namespace mplot
{
    using mplot::visual_state;
    using mplot::visual_options;
    using mplot::perspective_type;
    using mplot::direction_event;
    using mplot::direction_data;
    using mplot::VisualOwnable;

    using mplot::VisualModel;

    using mplot::VisualResources;

    using mplot::VisualTextModel;

    using mplot::VisualDataModel;

    using mplot::CoordArrows;

//  using mplot::Visual;
}
