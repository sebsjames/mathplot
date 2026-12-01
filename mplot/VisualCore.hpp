/*
 * A 'core' of the mathplot architecture uses functionals. GCC and VisualStudio have trouble
 * compiling these unless they are all #included together.
 */
#include <complex> // Used in VisualDataModel, but #include first for GCC
#include <mplot/VisualOwnable.hpp>
#include <mplot/VisualModel.hpp>
#include <mplot/VisualDataModel.hpp>
#include <mplot/VisualResources.hpp>
#include <mplot/VisualTextModel.hpp>
#include <mplot/CoordArrows.hpp>
