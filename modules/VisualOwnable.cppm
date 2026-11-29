/*!
 * \file
 *
 * Awesome graphics code for high performance graphing and visualisation.
 *
 * This is intermediate class that sets up (multicontext aware) GL, leaving choice of window system
 * (GLFW3/Qt/wx/etc) to a derived class such as mplot::Visual or mplot::qt::viswidget.
 *
 * This class is 'ownable', and can be used in other window drawing system such as Qt and wx, as
 * well as within mplot::Visual, which marries it with the GLFW3 windowing system.
 *
 * Created by Seb James on 2026/11/29, as a wrapper around a header.
 *
 * \author Seb James
 * \date March 2025
 */
module;

#include <mplot/VisualOwnable.hpp>

export module mplot.visualownable;

export import mplot.version;

export namespace mplot
{
    using mplot::visual_state;
    using mplot::visual_options;
    using mplot::perspective_type;
    using mplot::direction_event;
    using mplot::direction_data;
    using mplot::VisualOwnable;
} // namespace mplot
