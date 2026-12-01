module;

#include <mplot/VisualOwnable.hpp>

export module mplot.visualownable;

export import mplot.version;
export import mplot.gl.version;

export namespace mplot
{
    using mplot::visual_state;
    using mplot::visual_options;
    using mplot::perspective_type;
    using mplot::direction_event;
    using mplot::direction_data;
    using mplot::VisualOwnable;
}
