/*
 * A VisualModel for rendering a set of 3D OR 2D axes,
 */
module;

#include <cstdint>
#include <iostream>
#include <string>
#include <deque>
#include <utility>

#ifndef MPLOT_COMPILE_CORE_AS_MODULES
# include <mplot/VisualModel.hpp>
#endif

export module mplot.axesvisual;

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visualmodel;
#endif

export import sm.mathconst;
import sm.scale;
import sm.vec;
import sm.quaternion;

import mplot.visualfont;
import mplot.graphing;
import mplot.graphstyles; // Share tickstyle, axestyle

export namespace mplot
{
    template <typename F, std::int32_t dims = 2, std::int32_t glver = mplot::gl::version_4_1> requires (dims == 2 || dims == 3)
    class AxesVisual : public VisualModel<glver>
    {
    public:
        //! Constructor
        //! \param sp shader program id
        //! \param tsp text shader program id
        //! \param _offset The offset within mplot::Visual space to place these axes
        AxesVisual (const sm::vec<float> _offset)
        {
            this->viewmatrix.translate (_offset);
            this->x_scale.do_autoscale = true;
            this->y_scale.do_autoscale = true;
            this->z_scale.do_autoscale = true;
        }

        void initializeVertices()
        {
            // First compute the x/y/z scales. Set the range_max of each to the ends of
            // the axes leaving range_mins at 0.
            this->x_scale.output_range.max = this->axis_ends[0];
            this->y_scale.output_range.max = this->axis_ends[1];

            this->x_scale.compute_scaling (this->input_min[0], this->input_max[0]);
            this->y_scale.compute_scaling (this->input_min[1], this->input_max[1]);

            if constexpr (dims == 3) {
                this->z_scale.output_range.max = this->axis_ends[2];
                this->z_scale.compute_scaling (this->input_min[2], this->input_max[2]);
            }

            // Now ensure that this->[x/y/z]tick_posns/[x/y/z]ticks are populated
            this->computeTickPositions();
            this->drawAxes();
            // Draw ticks, tick labels and axis labels
            this->drawTicks();
            this->drawTickLabels();
            this->drawAxisLabels();
        }

        //! Based on axis scaling, compute tick positions
        void computeTickPositions()
        {
            if (this->manualticks == true) {
                std::cout << "Writeme: Implement a manual tick-setting scheme\n";
            } else {
                // Compute locations for ticks...
                F _xmin = this->x_scale.inverse_one (this->x_scale.output_range.min);
                F _xmax = this->x_scale.inverse_one (this->x_scale.output_range.max);
                float realmin = this->x_scale.inverse_one (0);
                float realmax = this->x_scale.inverse_one (this->axis_ends[0]);
                this->xticks = mplot::graphing::maketicks<F> (_xmin, _xmax, realmin, realmax, F{5}, F{13});
                this->xtick_posns.resize (this->xticks.size());
                this->x_scale.transform (xticks, xtick_posns);

                F _ymin = this->y_scale.inverse_one (this->y_scale.output_range.min);
                F _ymax = this->y_scale.inverse_one (this->y_scale.output_range.max);
                realmin = this->y_scale.inverse_one (0);
                realmax = this->y_scale.inverse_one (this->axis_ends[1]);
                this->yticks = mplot::graphing::maketicks<F> (_ymin, _ymax, realmin, realmax, F{5}, F{13});
                this->ytick_posns.resize (this->yticks.size());
                this->y_scale.transform (yticks, ytick_posns);

                if constexpr (dims == 3) {
                    F _zmin = this->z_scale.inverse_one (this->z_scale.output_range.min);
                    F _zmax = this->z_scale.inverse_one (this->z_scale.output_range.max);
                    realmin = this->z_scale.inverse_one (0);
                    realmax = this->z_scale.inverse_one (this->axis_ends[2]);
                    this->zticks = mplot::graphing::maketicks<F> (_zmin, _zmax, realmin, realmax, F{5}, F{13});
                    this->ztick_posns.resize (this->zticks.size());
                    this->z_scale.transform (zticks, ztick_posns);
                }
            }
        }

        //! Draw the axis bars
        void drawAxes()
        {
            // Draw the main axes x. Draw a rectangular tube of side axislinewidth
            // (Specifying radius = axislinewidth/root(2) and 45 degree rotation)
            this->computeTube ({ -0.5f*axislinewidth,                   0, 0 }, // start
                               { this->axis_ends[0]+0.5f*axislinewidth, 0, 0 }, // end
                               -sm::vec<>::uy(), sm::vec<>::uz(),
                               this->axiscolour, this->axiscolour,
                               sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                               4, sm::mathconst<float>::pi_over_4);
            // y
            this->computeTube ({ 0, -0.5f*axislinewidth,                   0 },
                               { 0, this->axis_ends[1]+0.5f*axislinewidth, 0 },
                               sm::vec<>::ux(), sm::vec<>::uz(),
                               this->axiscolour, this->axiscolour,
                               sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                               4, sm::mathconst<float>::pi_over_4);

            if constexpr (dims == 3) {
                // z
                this->computeTube ({0, 0, -0.5f*axislinewidth},
                                   {0, 0, this->axis_ends[2]+0.5f*axislinewidth},
                                   sm::vec<>::ux(), sm::vec<>::uy(),
                                   this->axiscolour, this->axiscolour,
                                   sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                   4, sm::mathconst<float>::pi_over_4);
            }

            // Complete the box side panels if required
            if (this->axisstyle == axisstyle::box || this->axisstyle == axisstyle::panels) {
                // x
                if constexpr (dims == 3) {
                    this->computeTube ({ -0.5f*axislinewidth,                   0, this->axis_ends[2] },
                                       { this->axis_ends[0]+0.5f*axislinewidth, 0, this->axis_ends[2] },
                                       -sm::vec<>::uy(), sm::vec<>::uz(),
                                       this->axiscolour2, this->axiscolour2,
                                       sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                       4, sm::mathconst<float>::pi_over_4);
                }
                this->computeTube ({ -0.5f*axislinewidth,                   this->axis_ends[1], 0 },
                                   { this->axis_ends[0]+0.5f*axislinewidth, this->axis_ends[1], 0 },
                                   -sm::vec<>::uy(), sm::vec<>::uz(),
                                   this->axiscolour2, this->axiscolour2,
                                   sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                   4, sm::mathconst<float>::pi_over_4);
                // y
                if constexpr (dims == 3) {
                    this->computeTube ({ 0, -0.5f*axislinewidth,                   this->axis_ends[2] },
                                       { 0, this->axis_ends[1]+0.5f*axislinewidth, this->axis_ends[2] },
                                       sm::vec<>::ux(), sm::vec<>::uz(),
                                       this->axiscolour2, this->axiscolour2,
                                       sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                       4, sm::mathconst<float>::pi_over_4);
                }
                this->computeTube ({ this->axis_ends[0], -0.5f*axislinewidth,                   0 },
                                   { this->axis_ends[0], this->axis_ends[1]+0.5f*axislinewidth, 0 },
                                   sm::vec<>::ux(), sm::vec<>::uz(),
                                   this->axiscolour2, this->axiscolour2,
                                   sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                   4, sm::mathconst<float>::pi_over_4);
                if constexpr (dims == 3) {
                    // z
                    this->computeTube ({ this->axis_ends[0], 0, -0.5f*axislinewidth },
                                       { this->axis_ends[0], 0, this->axis_ends[2]+0.5f*axislinewidth },
                                       sm::vec<>::ux(), sm::vec<>::uy(),
                                       this->axiscolour2, this->axiscolour2,
                                       sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                       4, sm::mathconst<float>::pi_over_4);
                    this->computeTube ({ 0, this->axis_ends[1], -0.5f*axislinewidth },
                                       { 0, this->axis_ends[1], this->axis_ends[2]+0.5f*axislinewidth },
                                       sm::vec<>::ux(), sm::vec<>::uy(),
                                       this->axiscolour2, this->axiscolour2,
                                       sm::mathconst<float>::one_over_root_2*this->axislinewidth,
                                       4, sm::mathconst<float>::pi_over_4);
                }
            }

            if (this->axisstyle == axisstyle::box) {
                // Last few here.
            }
        }

        // Draw the tick marks on each axis
        void drawTicks()
        {
            float tl = -this->ticklength;
            if (this->tickstyle == tickstyle::ticksin) { tl = this->ticklength; }
            // x ticks
            for (auto xt : this->xtick_posns) {
                this->computeFlatLine ({(float)xt, 0.0f, 0.0f},
                                       {(float)xt, tl,   0.0f}, sm::vec<>::uz(),
                                       this->axiscolour, this->axislinewidth*0.5f);
            }
            // y ticks
            for (auto yt : this->ytick_posns) {
                this->computeFlatLine ({tl, (float)yt, 0.0f},
                                       {0.0f, (float)yt, 0.0f}, sm::vec<>::uz(),
                                       this->axiscolour, this->axislinewidth*0.5f);
            }

            if constexpr (dims == 3) {
                // z ticks
                for (auto zt : this->ztick_posns) {
                    this->computeFlatLine ({tl, 0.0f, (float)zt},
                                           {0.0f, 0.0f, (float)zt}, sm::vec<>::uy(),
                                           this->axiscolour, this->axislinewidth*0.5f);
                }
            }
        }

        static constexpr float max_label_prop = 0.9f;

        //! Draw the tick labels (the numbers)
        void drawTickLabels()
        {
            // Reset these members
            this->xtick_height = 0.0f;
            this->ytick_width = 0.0f;
            this->ztick_height = 0.0f;
            this->ztick_width = 0.0f;

            float x_for_yticks = 0.0f;
            float y_for_xticks = 0.0f;
            float y_for_zticks = 0.0f;

            // Pre-test the xtick labels to see if the length of the labels would make the text
            // too crowded. If so, reduce font size. The combined length of the longest tick
            // label should be less than the proportion 'max_label_prop' of the xtick
            // spacing. Note that this comes AFTER the logic in maketicks() which could in
            // principle be changed to reduce the number of ticks when the number of ticks
            // combined with the font size and tick label string length might cause problems.
            float x_font_factor = 1.0f;
            float max_label_length = 0.0f;
            float xtick_spacing = this->input_max[0] - this->input_min[0];
            {
                if (this->xtick_posns.size() >= 2) { xtick_spacing = this->xtick_posns[1] - this->xtick_posns[0]; }
                // Create a temporary VisualTextModel to find the length of all the tick text
                auto lbl = this->makeVisualTextModel (tf);
                // Find longest string (more or less)
                for (std::uint32_t i = 0; i < this->xtick_posns.size(); ++i) {
                    std::string s = mplot::graphing::number_format (this->xticks[i], this->xticks[i==0 ? 1 : i-1]);
                    mplot::TextGeometry geom = lbl->getTextGeometry (s);
                    max_label_length = geom.width() > max_label_length ? geom.width() : max_label_length;
                }
            }

            if (max_label_length > max_label_prop * xtick_spacing) {
                // Labels are too long, compute the adjustment factor
                x_font_factor = (xtick_spacing * max_label_prop) / max_label_length;
            }

            for (std::uint32_t i = 0; i < this->xtick_posns.size(); ++i) {
                std::string s = mplot::graphing::number_format (this->xticks[i], this->xticks[i==0 ? 1 : i-1]);
                // Issue: I need the width of the text ss.str() before I can create the
                // VisualTextModel, so need a static method like this:
                tf.fontsize = x_font_factor * this->tf.fontsize;
                auto lbl = this->makeVisualTextModel (tf);
                //tf.fontsize = this->tf.fontsize; // don't reset, so that the y labels have same factor
                mplot::TextGeometry geom = lbl->getTextGeometry (s);
                this->xtick_height = geom.height() > this->xtick_height ? geom.height() : this->xtick_height;
                this->xtick_width = geom.width() > this->xtick_width ? geom.width() : this->xtick_width;
                auto lblpos = sm::vec<float>{
                    static_cast<float>(this->xtick_posns[i]) - geom.half_width(),
                    y_for_xticks - (this->xticklabelgap + geom.height()),
                    0.0f
                };
                lbl->setupText (s, lblpos + this->viewmatrix.translation(), this->axiscolour);
                this->texts.push_back (std::move(lbl));
            }

            for (std::uint32_t i = 0; i < this->ytick_posns.size(); ++i) {
                std::string s = mplot::graphing::number_format (this->yticks[i], this->yticks[i==0 ? 1 : i-1]);
                auto lbl = this->makeVisualTextModel (tf);
                mplot::TextGeometry geom = lbl->getTextGeometry (s);
                this->ytick_height = geom.height() > this->ytick_height ? geom.height() : this->ytick_height;
                this->ytick_width = geom.width() > this->ytick_width ? geom.width() : this->ytick_width;
                auto lblpos = sm::vec<float>{
                    x_for_yticks - this->yticklabelgap - geom.width(),
                    static_cast<float>(this->ytick_posns[i]) - geom.half_height(),
                    0.0f
                };
                lbl->setupText (s, lblpos + this->viewmatrix.translation(), this->axiscolour);
                this->texts.push_back (std::move(lbl));
            }
            if constexpr (dims == 3) {
                for (std::uint32_t i = 0; i < this->ztick_posns.size(); ++i) {
                    std::string s = mplot::graphing::number_format (this->zticks[i], this->zticks[i==0 ? 1 : i-1]);
                    auto lbl = this->makeVisualTextModel (tf);
                    mplot::TextGeometry geom = lbl->getTextGeometry (s);
                    this->ztick_height = geom.height() > this->ztick_height ? geom.height() : this->ztick_height;
                    this->ztick_width = geom.width() > this->ztick_width ? geom.width() : this->ztick_width;
                    auto lblpos = sm::vec<float>{
                        y_for_zticks - this->zticklabelgap - geom.width(),
                        0.0f,
                        static_cast<float>(this->ztick_posns[i])
                    };
                    lbl->setupText (s, lblpos + this->viewmatrix.translation(), this->axiscolour);
                    this->texts.push_back (std::move(lbl));
                }
            }
        }

        //! Draw the axis labels
        void drawAxisLabels()
        {
            // x axis label (easy)
            auto lbl = this->makeVisualTextModel (tf);
            mplot::TextGeometry geom = lbl->getTextGeometry (this->xlabel);
            auto lblpos = sm::vec<float>{
                0.5f * this->axis_ends[0] - geom.half_width() + this->xaxislabelshift,
                -(this->xaxislabelgap + this->xticklabelgap + geom.height() + this->xtick_height),
                0.0f
            };
            lbl->setupText (this->xlabel, lblpos + this->viewmatrix.translation(), this->axiscolour);
            this->texts.push_back (std::move(lbl));

            // y axis label (have to rotate)
            lbl = this->makeVisualTextModel (tf);
            geom = lbl->getTextGeometry (this->ylabel);

            // Rotate label if it's long
            float leftshift = geom.width();
            float downshift = geom.height();
            if (geom.width() > 2.0f * this->tf.fontsize) { // rotate so shift by text height
                leftshift = geom.height();
                downshift = geom.half_width();
            }

            lblpos = sm::vec<float>{
                -(this->yaxislabelgap + leftshift + this->yticklabelgap + this->ytick_width),
                0.5f * this->axis_ends[1] - downshift + this->yaxislabelshift,
                0.0f
            };

            if (geom.width() > 2.0f * this->tf.fontsize) {
                sm::quaternion<float> leftrot(sm::vec<>::uz(), sm::mathconst<float>::pi_over_2);
                lbl->setupText (this->ylabel, leftrot, lblpos + this->viewmatrix.translation(), this->axiscolour);
            } else {
                lbl->setupText (this->ylabel, lblpos + this->viewmatrix.translation(), this->axiscolour);
            }
            this->texts.push_back (std::move(lbl));

            if constexpr (dims == 3) {
                // z axis
                lbl = this->makeVisualTextModel (tf);
                geom = lbl->getTextGeometry (this->zlabel);
                lblpos = sm::vec<float>{
                    -(this->zaxislabelgap + this->zticklabelgap + geom.width() + this->ztick_width),
                    0.0f,
                    0.5f * this->axis_ends[1] - geom.half_height() + zaxislabelshift
                };
                lbl->setupText (this->zlabel, lblpos + this->viewmatrix.translation(), this->axiscolour);
                this->texts.push_back (std::move(lbl));
            }
        }

        //! Set the input_min to be the values at the zero points of the graph axes
        sm::vec<F, 3> input_min = { F{0}, F{0}, F{0} };
        //! Set the input_max to be the values at the maxes of the graph axes
        sm::vec<F, 3> input_max = { F{1}, F{1}, F{1} };

        // Axes parameters

        //! x axis max location in model space. Default behaviour is a 1x1x1 cube
        sm::vec<F, 3> axis_ends = {F{1}, F{1}, F{1}};
        //! colour for the axis box/lines. Text also takes this colour.
        sm::vec<float, 3> axiscolour = { 0.0f, 0.0f, 0.0f };
        sm::vec<float, 3> axiscolour2 = { 0.7f, 0.7f, 0.7f };
        //! Set axis and text colours for a dark or black background
        bool darkbg = false;
        //! The line width of the main axis bars
        float axislinewidth = 0.006f;
        //! How long should the ticks be?
        float ticklength = 0.02f;
        //! Ticks in or ticks out? Or something else?
        mplot::tickstyle tickstyle = tickstyle::ticksout;
        //! What sort of axes to draw: box, cross or leftbottom
        mplot::axisstyle axisstyle = axisstyle::box;
        //! Show gridlines where the tick lines are?
        bool showgrid = false;
        //! Should ticks be manually set?
        bool manualticks = false;
        //! A scaling for the x axis
        sm::scale<F> x_scale;
        //! A scaling for the y axis
        sm::scale<F> y_scale;
        //! A scaling for the z axis
        sm::scale<F> z_scale;
        //! The xtick values that should be displayed
        std::deque<F> xticks;
        //! The positions, along the x axis (in model space) for the xticks
        std::deque<F> xtick_posns;
        //! The ytick values that should be displayed
        std::deque<F> yticks;
        //! The positions, along the y axis (in model space) for the yticks
        std::deque<F> ytick_posns;
        //! The ztick values that should be displayed
        std::deque<F> zticks;
        //! The positions, along the y axis (in model space) for the yticks
        std::deque<F> ztick_posns;
        // 'Main text features' - the default font, size and resolution (colour is also in here, but it is usually overridden by axiscolour)
        mplot::TextFeatures tf = { 0.05f, 24, false, mplot::colour::black, mplot::VisualFont::DVSans };
        //! A separate font for the axis labels, in case these should be different from the tick labels
        mplot::TextFeatures tf_axislabel = { 0.05f, 24, false, mplot::colour::black, mplot::VisualFont::DVSans };
        //! Gap to axis tick labels. One attribute for each of x, y and z axes. This is not a vec<>
        //! because it would be confusing because ticklabelgap[0] would be a shift for the x axis
        //! and is thus a shift in the 'y' direction!
        float xticklabelgap = 0.05f;
        float yticklabelgap = 0.05f;
        float zticklabelgap = 0.05f;
        //! Gap from tick labels to axis label. One attribute for each of x, y and z axes
        float xaxislabelgap = 0.05f;
        float yaxislabelgap = 0.05f;
        float zaxislabelgap = 0.05f;
        //! A shift (+ve for 'right' wrt to the text) of the axis label
        float xaxislabelshift = 0.0f;
        float yaxislabelshift = 0.0f;
        float zaxislabelshift = 0.0f;
        //! The x axis label
        std::string xlabel = "x";
        //! The y axis label
        std::string ylabel = "y";
        //! The z axis label
        std::string zlabel = "z";
    protected:
        //! xtick label height
        float xtick_height = 0.0f;
        //! ytick label height
        float ytick_height = 0.0f;
        //! ztick label height
        float ztick_height = 0.0f;
        //! xtick label width
        float xtick_width = 0.0f;
        //! ytick label width
        float ytick_width = 0.0f;
        //! ztick label width
        float ztick_width = 0.0f;
    };

} // namespace mplot
