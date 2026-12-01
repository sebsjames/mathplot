/*!
 * \file
 *
 * cppm wrapper
 *
 * \author Seb James
 * \date Nov 2026
 */
module;

#include <mplot/Visual.hpp>

export module mplot.visual;

export import mplot.visualownable;
export import mplot.visualdatamodel;
export import mplot.visualresources;
export import mplot.visualtextmodel;
export import mplot.coordarrows;

export namespace mplot
{
    using mplot::Visual;
}
