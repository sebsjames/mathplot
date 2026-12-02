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

export import sm.vec;
export import sm.vvec;
export import sm.scale;
export import sm.flags;
export import sm.mat;
export import sm.quaternion;
export import mplot.keys;
export import mplot.colour;
export import mplot.colourmap;

export import mplot.visualownable;
export import mplot.visualmodel;
export import mplot.visualdatamodel;
export import mplot.visualresources;
export import mplot.visualtextmodel;
export import mplot.coordarrows;

export namespace mplot
{
    using mplot::Visual;
}
