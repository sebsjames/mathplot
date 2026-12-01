module;

#include <cstdint>
#include <cmath>
#include <iostream>
#include <vector>
#include <array>
#include <set>

#ifndef MPLOT_COMPILE_CORE_AS_MODULES
# include <mplot/VisualDataModel.hpp> // need this if #include <mplot/Visual.hpp>
# include <mplot/VisualResources.hpp>
#endif

export module mplot.hexgridvisual;

import sm.vec;
import sm.vvec;
export import sm.hexgrid;
import sm.scale;

export import mplot.gl.version;
export import mplot.colourmap;
import mplot.tools;

// Need this if we used import mplot.visual;
#ifdef MPLOT_COMPILE_CORE_AS_MODULES
export import mplot.visualdatamodel;
import mplot.visualresources;
#endif

export namespace mplot
{
    enum class HexVisMode
    {
        Triangles, // Render triangles with a triangle vertex at the centre of each Hex. Fast (x3.7 cf. HexInterp).
        HexInterp  // Render each hex as an actual hex made of 6 triangles.
        // Could add HexBars - like the Giant's Causeway in Co. Antrim
    };

    //! The template argument T is the type of the data which this HexGridVisual
    //! will visualize and the type for the hexgrid.
    template <class T, sm::hexalign A = sm::hexalign::point_up, std::int32_t glver = mplot::gl::version_4_1>
    class HexGridVisual : public VisualDataModel<T,glver>
    {
    public:
        //! Construct with a hexgrid and the usual model offset
        HexGridVisual(const sm::hexgrid<T, A>* _hg, const sm::vec<float> _offset)
        {
            this->ncol = 4;
            this->viewmatrix.translate (_offset);
            this->zScale.identity_scaling();
            this->colourScale.do_autoscale = true;
            this->colourScale2.do_autoscale = true;
            this->colourScale3.do_autoscale = true;
            this->hg = _hg;
        }

        //! Hexes to mark out. There are hex iterators, that I can do if (markedHexes.count(hi)) {}
        std::set<std::uint32_t> markedHexes;

        //! Mark a hex at location r,g,b=0 - it should be outlined with a ring, or
        //! something, so that it is visible.
        void markHex (std::uint32_t hi) { this->markedHexes.insert(hi); }

        //! Show a set of hexes at the zero?
        bool zerogrid = false;

        //! Show boundary as 'marked' hexes?
        bool showboundary = false;

        //! Show centre hex as a 'marked' hex?
        bool showcentre = false;

        //! Set false to omit the hexes
        bool showhexes = true;

        //! Could make hexes bigger or smaller across the hexgrid (to show one signal on top of another)
        float hex_size_factor = 1.0f;

        //! Draw hex with full alpha=1 only if |signal| is above this threshold (scalarData
        //! only). Compared against the dcolour value, which is in range 0->1
        float hex_draw_threshold = 0.0f;

        //! If you want to just see the below-hex_draw_threshold hexes, set this to a low value like
        //! 0.1. 0.0 makes those hexes vanish completely.
        float hex_invisible_alpha = 0.0f;

        void initializeVertices() { this->initializeVertices (false); }
        //! Do the computations to initialize the vertices that will represent the
        //! hexgrid.
        void initializeVertices(const bool update)
        {
            this->idx = 0;
            this->determine_datasize();
            if (this->datasize == 0) { return; }

            switch (this->hexVisMode) {
            case HexVisMode::Triangles:
            {
                this->initializeVerticesTris (update);
                break;
            }
            case HexVisMode::HexInterp:
            default:
            {
                this->initializeVerticesHexesInterpolated();
                break;
            }
            }
        }

        // This locally defined reinit function knows that we don't want to clear vertexPositions/vertexNormals
        void reinit_on_update()
        {
            mplot::VisualResources<glver>::i().setContext (this->parentVis);
            // No need to set idx to 0 on an update, or clear/empty vertex/indices containers
            this->initializeVertices (true); // true for 'update' not 'initial build'
            this->reinit_buffers(); // could potentially be 'reinit_position_color_buffers_only()'
        }

        // Override the updateData method
        void updateData (const std::vector<T>* _data)
        {
            this->scalarData = _data;
            switch (this->hexVisMode) {
            case HexVisMode::Triangles:
            {
                this->reinit_on_update(); // instead of VisualDataModel<T,glver>::reinit().
                break;
            }
            default:
            {
                VisualDataModel<T,glver>::reinit();
                break;
            }
            }
        }

        // reinitColours is a more modern scheme for a fast update. This is useful if your hexgrid
        // is kept flat and so you can leave all the vertexPositions in place, and change only the
        // colours.
        void reinitColours()
        {
            std::uint32_t nhex = this->hg->num();

            this->setupScaling();

            if (this->hexVisMode == HexVisMode::Triangles) {
                // Reinit triangle mesh colours
                if (this->vertexColors.size() < this->ncol * nhex) {
                    throw std::runtime_error ("vertexColors is too small to reinitColours");
                }
                for (std::uint32_t hi = 0; hi < nhex; ++hi) {

                    std::array<float, 4> blkclr = {0,0,0,1};

                    // If this hex is below hex_draw_threshold then draw with transparency
                    if (this->scalarData != nullptr && this->hex_draw_threshold != 0.0f) {
                        if (std::abs(this->dcolour[hi]) <= this->hex_draw_threshold) {
                            blkclr[3] = this->hex_invisible_alpha;
                        }
                    }
                    std::array<float, 3> _clr = this->setColour (hi);
                    std::array<float, 4> clr = { _clr[0], _clr[1], _clr[2], blkclr[3] };

                    if (this->markedHexes.count(hi)) {
                        this->vertexColors[hi * this->ncol] = blkclr[0];
                        this->vertexColors[hi * this->ncol + 1] = blkclr[1];
                        this->vertexColors[hi * this->ncol + 2] = blkclr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * this->ncol + 3] = blkclr[3]; }
                    } else {
                        this->vertexColors[hi * this->ncol] = clr[0];
                        this->vertexColors[hi * this->ncol + 1] = clr[1];
                        this->vertexColors[hi * this->ncol + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * this->ncol + 3] = clr[3]; }
                    }
                }

            } else {
                // Reinit hex mesh colours
                if (this->vertexColors.size() < 7u * nhex) {
                    throw std::runtime_error ("vertexColors is too small to reinitColours");
                }
                for (std::uint32_t hi = 0; hi < nhex; ++hi) {

                    std::array<float, 4> blkclr = {0,0,0,1};

                    // If this hex is below hex_draw_threshold then draw with transparency
                    if (this->scalarData != nullptr && this->hex_draw_threshold != 0.0f) {
                        if (std::abs(this->dcolour[hi]) <= this->hex_draw_threshold) {
                            blkclr[3] = this->hex_invisible_alpha;
                        }
                    }
                    std::array<float, 3> _clr = this->setColour (hi);
                    std::array<float, 4> clr = { _clr[0], _clr[1], _clr[2], blkclr[3] };

                    const std::uint32_t istart = 7u * this->ncol;
                    if (std::isnan(this->dcolour[hi])) {
                        // 7 colour vertices per hex, so 7 * ncol = istart locations in vertexColors
                        this->vertexColors[hi * istart] = clr[0];
                        this->vertexColors[hi * istart + 1] = clr[1];
                        this->vertexColors[hi * istart + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * istart + 3] = clr[3]; }
                        // Could also set the blkclrs but assume they are unchanging
                    } else {

                        bool mhex = this->markedHexes.count(hi);

                        this->vertexColors[hi * istart + this->ncol * 0] = clr[0];
                        this->vertexColors[hi * istart + this->ncol * 0 + 1] = clr[1];
                        this->vertexColors[hi * istart + this->ncol * 0 + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 0 + 3] = clr[3]; }
                        //2
                        if (mhex) {
                            this->vertexColors[hi * istart + this->ncol * 1] = blkclr[0];
                            this->vertexColors[hi * istart + this->ncol * 1 + 1] = blkclr[1];
                            this->vertexColors[hi * istart + this->ncol * 1 + 2] = clr[2];
                        } else {
                            this->vertexColors[hi * istart + this->ncol * 1] = clr[0];
                            this->vertexColors[hi * istart + this->ncol * 1 + 1] = clr[1];
                            this->vertexColors[hi * istart + this->ncol * 1 + 2] = clr[2];
                        }
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 1 + 3] = clr[3]; }

                        //3
                        this->vertexColors[hi * istart + this->ncol * 2] = clr[0];
                        this->vertexColors[hi * istart + this->ncol * 2 + 1] = clr[1];
                        this->vertexColors[hi * istart + this->ncol * 2 + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 2 + 3] = clr[3]; }
                        //4
                        if (mhex) {
                            this->vertexColors[hi * istart + this->ncol * 3] = blkclr[0];
                            this->vertexColors[hi * istart + this->ncol * 3 + 1] = blkclr[1];
                            this->vertexColors[hi * istart + this->ncol * 3 + 2] = clr[2];
                        } else {
                            this->vertexColors[hi * istart + this->ncol * 3] = clr[0];
                            this->vertexColors[hi * istart + this->ncol * 3 + 1] = clr[1];
                            this->vertexColors[hi * istart + this->ncol * 3 + 2] = clr[2];
                        }
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 3 + 3] = clr[3]; }
                        //5
                        this->vertexColors[hi * istart + this->ncol * 4] = clr[0];
                        this->vertexColors[hi * istart + this->ncol * 4 + 1] = clr[1];
                        this->vertexColors[hi * istart + this->ncol * 4 + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 4 + 3] = clr[3]; }
                        //6
                        if (mhex) {
                            this->vertexColors[hi * istart + this->ncol * 5] = blkclr[0];
                            this->vertexColors[hi * istart + this->ncol * 5 + 1] = blkclr[1];
                            this->vertexColors[hi * istart + this->ncol * 5 + 2] = clr[2];
                        } else {
                            this->vertexColors[hi * istart + this->ncol * 5] = clr[0];
                            this->vertexColors[hi * istart + this->ncol * 5 + 1] = clr[1];
                            this->vertexColors[hi * istart + this->ncol * 5 + 2] = clr[2];
                        }
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 5 + 3] = clr[3]; }
                        //7
                        this->vertexColors[hi * istart + this->ncol * 6] = clr[0];
                        this->vertexColors[hi * istart + this->ncol * 6 + 1] = clr[1];
                        this->vertexColors[hi * istart + this->ncol * 6 + 2] = clr[2];
                        if (this->ncol == 4) { this->vertexColors[hi * istart + this->ncol * 6 + 3] = clr[3]; }
                    }
                }
            }

            this->reinit_colour_buffer();
        }

        // Initialize vertex buffer objects and vertex array object.

        /*!
         * Initialize as triangled. Gives a smooth surface with much less compute than
         * initializeVerticesHexesInterpolated.
         *
         * If update is true, then we are updating an existing HexGridVisual, and that
         * means we don't need to re-generate the indices OR change the normals.
         */
        void initializeVerticesTris (const bool update)
        {
            std::uint32_t nhex = this->hg->num();

            this->setupScaling();

            std::array<float, 4> blkclr = {0,0,0,1};

            if (update == false) {
                this->vertexPositions.resize (3u * nhex);
                this->vertexNormals.resize (3u * nhex);
                this->vertexColors.resize (this->ncol * nhex);
                this->indices.reserve (6u * nhex);
            }

            for (std::uint32_t hi = 0; hi < nhex; ++hi) {

                // If this hex is below hex_draw_threshold then draw an invisible hex and move on
                if (this->scalarData != nullptr && this->hex_draw_threshold != 0.0f) {
                    if (std::abs(this->dcolour[hi]) <= this->hex_draw_threshold) {
                        blkclr[3] = this->hex_invisible_alpha; // our hex_alpha
                    }
                }

                std::array<float, 3> _clr = this->setColour (hi);
                std::array<float, 4> clr = { _clr[0], _clr[1], _clr[2], blkclr[3] };

                // If dataCoords has been populated, use these for hex positions, allowing for
                // mapping of the 2D hexgrid onto a 3D manifold.
                if (this->dataCoords == nullptr) {
                    sm::vec<T, 3> crd = { this->hg->d_x[hi], this->hg->d_y[hi], this->dcopy[hi] };
                    sm::vec<float, 3> p = crd.template as<float>();
                    if (update == false) {
                        this->vertexPositions[hi * 3] = p[0];
                        this->vertexPositions[hi * 3 + 1] = p[1];
                    }
                    this->vertexPositions[hi * 3 + 2] = p[2];

                } else { // Otherwise use the positions directly in the hexgrid:
                    const sm::vec<float, 3> p = (*this->dataCoords)[hi];
                    if (update == false) {
                        this->vertexPositions[hi * 3] = p[0];
                        this->vertexPositions[hi * 3 + 1] = p[1];
                    }
                    this->vertexPositions[hi * 3 + 2] = p[2];
                }
                if (this->markedHexes.count(hi)) {
                    this->vertexColors[hi * this->ncol] = blkclr[0];
                    this->vertexColors[hi * this->ncol + 1] = blkclr[1];
                    this->vertexColors[hi * this->ncol + 2] = blkclr[2];
                    if (this->ncol == 4) { this->vertexColors[hi * this->ncol + 3] = blkclr[3]; }
                } else {
                    this->vertexColors[hi * this->ncol] = clr[0];
                    this->vertexColors[hi * this->ncol + 1] = clr[1];
                    this->vertexColors[hi * this->ncol + 2] = clr[2];
                    if (this->ncol == 4) { this->vertexColors[hi * this->ncol + 3] = clr[3]; }
                }
                if (update == false) {
                    this->vertexNormals[hi * 3] = 0.0f;
                    this->vertexNormals[hi * 3 + 1] = 0.0f;
                    this->vertexNormals[hi * 3 + 2] = 1.0f;
                }
            }

            // Build indices based on neighbour relations in the hexgrid
            // Only needs to happen *on init*. On update, this will not change :)
            if (update == false) {
                std::size_t ind_sz = 0;
                for (std::uint32_t hi = 0; hi < nhex; ++hi) {
                    if (this->hg->has_n1(hi) && this->hg->has_n0(hi)) {
                        //std::cout << "1st triangle " << hi << "->" << NNE(hi) << "->" << NE(hi) << std::endl;
                        this->indices.resize (ind_sz + 3);
                        this->indices[ind_sz++] = hi;
                        this->indices[ind_sz++] = this->hg->n1(hi);
                        this->indices[ind_sz++] = this->hg->n0(hi);
                    }

                    if (this->hg->has_n3(hi) && this->hg->has_n4(hi)) {
                        //std::cout << "2nd triangle " << hi << "->" << NW(hi) << "->" << NSW(hi) << std::endl;
                        this->indices.resize (ind_sz + 3);
                        this->indices[ind_sz++] = hi;
                        this->indices[ind_sz++] = this->hg->n3(hi);
                        this->indices[ind_sz++] = this->hg->n4(hi);
                    }
                }
                this->idx = nhex;

                // Boundary can be drawn on non-update
                if (this->showboundary == true) { this->computeHexgridBoundary(); }
            }
        }

        //! Initialize as hexes, with z position of each of the 6
        //! outer edges of the hexes interpolated, but a single colour
        //! for each hex. Gives a smooth surface.
        void initializeVerticesHexesInterpolated()
        {
            if (this->showhexes == true) {
                this->computeHexes();
            }
            // Boundary
            if (this->showboundary == true) {
                this->computeHexgridBoundary();
            }
            // Optionally show a Flat surface for the zero plane
            if (this->zerogrid == true) {
                this->computeZerogridIndices();
            }
            // End trial grid
        }

        // Draw carefully around the boundary with tubes or lines or quads
        void computeHexgridBoundary()
        {
            constexpr std::array<float, 3> clr = {};
            constexpr std::array<float, 3> clr0 = { 0.1f, 0.1f, 0.1f };
            sm::mat<float, 3> lt (this->hg->tfm.template as<float>());
            //std::cout << "lt:\n" << lt << std::endl;

            for (auto hptr : this->hg->bhexen) {
                std::uint32_t hi = hptr->vi;
                // Look at each possible neighbour direction and see if we need a tube
                for (std::uint32_t i = 0; i < 6; ++i) {
                    if (this->hg->has_neighbour (hi, i) == false) {
                        // There's no neighbour, so we need a tube. The logic is made complex by the
                        // need to angle the ends of the tubes correctly depending on the shape of
                        // the boundary
                        std::uint32_t i0 = (i + 5u) % 6u;
                        sm::vec<float, 3> c0 = lt * hptr->get_vertex_coord (i0).template as<float>().plus_one_dim (0.0f);
                        sm::vec<float, 3> c = lt * hptr->get_vertex_coord (i).template as<float>().plus_one_dim (0.0f);

                        sm::vec<float, 3> u0 = {}; // tube end normal for c0
                        sm::vec<float, 3> u = {}; // tube end normal for c
                        sm::vec<float> v = {};

                        std::uint32_t di = 0u; // direction to corner neighbour
                        std::uint32_t vi = 0u; // vector to cross with uz depends on if corner neighbour exists or not

                        di = (i + 5u) % 6u;
                        if (this->hg->has_neighbour (hi, di) == false) {
                            vi = (i + 5u) % 6u;
                        } else {
                            vi = i;
                        }
                        v = hptr->get_vertex (vi).template as<float>().plus_one_dim();
                        v.renormalize();
                        u0 = lt * v.cross (sm::vec<float>::uz());

                        di = (i + 1u) % 6u;
                        if (this->hg->has_neighbour (hi, di) == false) {
                            vi = i;
                        } else {
                            vi = (i + 5u) % 6u;
                        }
                        v = hptr->get_vertex (vi).template as<float>().plus_one_dim();
                        v.renormalize();
                        u = lt * v.cross (-sm::vec<float>::uz());

                        this->computeOpenFlaredTube (c0, c, u0, u, clr0, clr, this->hg->d / 12.0f, this->hg->d / 12.0f);
                    }
                }
            }
        }

        bool nan_or_inf (const float f) const { return (std::isnan (f) == true || std::isinf (f) == true); }

        // Compute vertices for the patchwork quilt of hexes
        void computeHexes()
        {
            // Here's a complication. In a transformed grid, we can't rely on these. Should be able
            // to *compute* them though.
            float sr = this->hg->get_sr();
            float dne = this->hg->get_d_to_ne();
            float lr = this->hg->get_lr();

            std::uint32_t nhex = this->hg->num();

            this->setupScaling(); // sets dcopy content

            // x and y coords on the hexgrid. May be replaced if dataCoords has been set.
            float _x = 0.0f;
            float _y = 0.0f;
            // These Ts are all floats, right?
            float datumC = 0.0f;   // datum at the centre
            float datumN0 = 0.0f;  // datum at the hex to the east (point_up) or north-east (flat_up)
            float datumN1 = 0.0f;  // etc
            float datumN2 = 0.0f;
            float datumN3 = 0.0f;
            float datumN4 = 0.0f;
            float datumN5 = 0.0f;

            float datum = 0.0f;
            float third = 0.3333333f;
            float half = 0.5f;
            sm::vec<float> vtx_0, vtx_1, vtx_2, /* vtx_3, vtx_4, vtx_5, vtx_6, */ vtx_tmp;

            sm::vec<float> coordC = {};
            sm::vec<float> coordN0 = {};
            sm::vec<float> coordN1 = {};
            sm::vec<float> coordN2 = {};
            sm::vec<float> coordN3 = {};
            sm::vec<float> coordN4 = {};
            sm::vec<float> coordN5 = {};

            // The rotation from the transformation in the hexgrid (if any)
            sm::mat<float, 3> lt (this->hg->tfm.template as<float>());

            // Scale hexes (dataCoords must be nullptr for this to take effect)
            if (this->hex_size_factor != 1.0f) {
                sm::mat<float, 3> scaler = sm::mat<float, 3>::identity() * this->hex_size_factor;
                lt = scaler * lt;
            }

            // If applicable, replace any infinities in dcopy
            std::set<std::uint32_t> infinities;
            if (this->dataCoords == nullptr) {
                for (std::uint32_t hi = 0; hi < nhex; ++hi) {
                    datumC = this->dcopy[hi]; // '_z'
                    if (datumC == std::numeric_limits<T>::infinity()) {
                        std::cout << "We got infinity, make datumC the mean of its neighbours\n";
                        datumC = 0.0f;
                        float nn = 0.0f;
                        if (this->hg->has_n0(hi)) {
                            if (this->nan_or_inf(this->dcopy[this->hg->n0(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n0(hi)]; // what if *this* is inf?
                                nn += 1.0f;
                            }
                        }
                        if (this->hg->has_n1(hi)) {
                            if (this->nan_or_inf (this->dcopy[this->hg->n1(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n1(hi)];
                                nn += 1.0f;
                            }
                        }
                        if (this->hg->has_n2(hi)) {
                            if (this->nan_or_inf (this->dcopy[this->hg->n2(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n2(hi)];
                                nn += 1.0f;
                            }
                        }
                        if (this->hg->has_n3(hi)) {
                            if (this->nan_or_inf (this->dcopy[this->hg->n3(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n3(hi)];
                                nn += 1.0f;
                            }
                        }
                        if (this->hg->has_n4(hi)) {
                            if (this->nan_or_inf (this->dcopy[this->hg->n4(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n4(hi)];
                                nn += 1.0f;
                            }
                        }
                        if (this->hg->has_n5(hi)) {
                            if (this->nan_or_inf (this->dcopy[this->hg->n5(hi)]) == false) {
                                datumC += this->dcopy[this->hg->n5(hi)];
                                nn += 1.0f;
                            }
                        }
                        if (nn > 0.0f) { datumC /= nn; }
                        this->dcopy[hi] = datumC;
                        infinities.insert (hi);
                    }
                }
            }

            for (std::uint32_t hi = 0; hi < nhex; ++hi) {

                float hex_alpha = 1.0f;
                // If this hex is below hex_draw_threshold then draw an invisible hex and move on
                if (this->scalarData != nullptr && this->hex_draw_threshold != 0.0f) {
                    if (std::abs(this->dcolour[hi]) <= this->hex_draw_threshold) {
                        hex_alpha = this->hex_invisible_alpha;
                    }
                }

                if (this->dataCoords == nullptr) {
                    _x = this->hg->d_x[hi];
                    _y = this->hg->d_y[hi];
                    // Use the linear scaled copy of the data, dcopy.
                    datumC = this->dcopy[hi]; // '_z'
                    datumN0 = this->hg->has_n0(hi) ? this->dcopy[this->hg->n0(hi)] : datumC; // datum Neighbour East
                    datumN1 = this->hg->has_n1(hi) ? this->dcopy[this->hg->n1(hi)] : datumC; // datum Neighbour North East
                    datumN2 = this->hg->has_n2(hi) ? this->dcopy[this->hg->n2(hi)] : datumC; // etc
                    datumN3 = this->hg->has_n3(hi) ? this->dcopy[this->hg->n3(hi)] : datumC;
                    datumN4 = this->hg->has_n4(hi) ? this->dcopy[this->hg->n4(hi)] : datumC;
                    datumN5 = this->hg->has_n5(hi) ? this->dcopy[this->hg->n5(hi)] : datumC;
                } else {
                    // Get coordinates from dataCoords
                    _x = (*this->dataCoords)[hi][0];
                    _y = (*this->dataCoords)[hi][1];
                    datumC = (*this->dataCoords)[hi][2];
                    coordC = (*this->dataCoords)[hi];

                    coordN0 = this->hg->has_n0(hi) ? (*this->dataCoords)[this->hg->n0(hi)] : (*this->dataCoords)[hi]; // datum Neighbour East
                    coordN1 = this->hg->has_n1(hi) ? (*this->dataCoords)[this->hg->n1(hi)] : (*this->dataCoords)[hi]; // datum Neighbour North East
                    coordN2 = this->hg->has_n2(hi) ? (*this->dataCoords)[this->hg->n2(hi)] : (*this->dataCoords)[hi]; // etc
                    coordN3 = this->hg->has_n3(hi) ? (*this->dataCoords)[this->hg->n3(hi)] : (*this->dataCoords)[hi];
                    coordN4 = this->hg->has_n4(hi) ? (*this->dataCoords)[this->hg->n4(hi)] : (*this->dataCoords)[hi];
                    coordN5 = this->hg->has_n5(hi) ? (*this->dataCoords)[this->hg->n5(hi)] : (*this->dataCoords)[hi];

                    datumN0 = coordN0[2];
                    datumN1 = coordN1[2];
                    datumN2 = coordN2[2];
                    datumN3 = coordN3[2];
                    datumN4 = coordN4[2];
                    datumN5 = coordN5[2];
                }

                // Use a single colour for each hex, even though hex z positions are
                // interpolated. Do the _colour_ scaling:
                std::array<float, 3> _clr = this->setColour (hi);
                std::array<float, 4> clr = { _clr[0], _clr[1], _clr[2], hex_alpha };
                if (this->showcentre && _x == 0.0f && _y == 0.0f) {
                    this->markHex (hi);
                }
                std::array<float, 4> blkclr = { 0.0f, 0.0f, 0.0f, hex_alpha };

                // First push the 7 positions of the triangle vertices, starting with the centre

                // Use the centre position as the first location for finding the normal vector
                vtx_0 = this->dataCoords == nullptr ? sm::vec<float>{ _x, _y, datumC } : coordC;
                this->vertex_push (vtx_0, this->vertexPositions);

                // A hexagon corner/vertex position
                sm::vec<float> crnr = {};

                // NE vertex
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n1(hi) && this->hg->has_n0(hi)) {
                        // Compute mean of this->data[hi] and NE and E hexes
                        datum = third * (datumC + datumN1 + datumN0);
                    } else if (this->hg->has_n1(hi) || this->hg->has_n0(hi)) {
                        if (this->hg->has_n1(hi)) {
                            datum = half * (datumC + datumN1);
                        } else {
                            datum = half * (datumC + datumN0);
                        }
                    } else {
                        datum = datumC;
                    }
                    // Have to rotate after subtracting the center.
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ sr, dne, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ dne, sr, 0 };
                    }
                    vtx_1 = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    // Similar logic, but for the coordinate, not just the data value
                    if (this->hg->has_n1(hi) && this->hg->has_n0(hi)) {
                        // Compute mean of coordC and NE and E hexes
                        vtx_1 = third * (coordC + coordN1 + coordN0);
                    } else if (this->hg->has_n1(hi) || this->hg->has_n0(hi)) {
                        if (this->hg->has_n1(hi)) {
                            vtx_1 = half * (coordC + coordN1);
                        } else {
                            vtx_1 = half * (coordC + coordN0);
                        }
                    } else {
                        vtx_1 = coordC;
                    }
                }
                this->vertex_push (vtx_1, this->vertexPositions);


                // SE vertex
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n0(hi) && this->hg->has_n5(hi)) {
                        datum = third * (datumC + datumN0 + datumN5);
                    } else if (this->hg->has_n0(hi) || this->hg->has_n5(hi)) {
                        if (this->hg->has_n0(hi)) {
                            datum = half * (datumC + datumN0);
                        } else {
                            datum = half * (datumC + datumN5);
                        }
                    } else {
                        datum = datumC;
                    }
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ sr, -dne, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ lr, 0, 0 };
                    }
                    vtx_2 = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    if (this->hg->has_n0(hi) && this->hg->has_n5(hi)) {
                        vtx_2 = third * (coordC + coordN0 + coordN5);
                    } else if (this->hg->has_n0(hi) || this->hg->has_n5(hi)) {
                        if (this->hg->has_n0(hi)) {
                            vtx_2 = half * (coordC + coordN0);
                        } else {
                            vtx_2 = half * (coordC + coordN5);
                        }
                    } else {
                        vtx_2 = coordC;
                    }
                }
                this->vertex_push (vtx_2, this->vertexPositions);


                // S
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n5(hi) && this->hg->has_n4(hi)) {
                        datum = third * (datumC + datumN5 + datumN4);
                    } else if (this->hg->has_n5(hi) || this->hg->has_n4(hi)) {
                        if (this->hg->has_n5(hi)) {
                            datum = half * (datumC + datumN5);
                        } else {
                            datum = half * (datumC + datumN4);
                        }
                    } else {
                        datum = datumC;
                    }
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ 0, -lr, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ dne, -sr, 0 };
                    }
                    vtx_tmp = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    if (this->hg->has_n5(hi) && this->hg->has_n4(hi)) {
                        vtx_tmp = third * (coordC + coordN5 + coordN4);
                    } else if (this->hg->has_n5(hi) || this->hg->has_n4(hi)) {
                        if (this->hg->has_n5(hi)) {
                            vtx_tmp = half * (coordC + coordN5);
                        } else {
                            vtx_tmp = half * (coordC + coordN4);
                        }
                    } else {
                        vtx_tmp = coordC;
                    }
                }
                this->vertex_push (vtx_tmp, this->vertexPositions);

                // SW
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n3(hi) && this->hg->has_n4(hi)) {
                        datum = third * (datumC + datumN3 + datumN4);
                    } else if (this->hg->has_n3(hi) || this->hg->has_n4(hi)) {
                        if (this->hg->has_n3(hi)) {
                            datum = half * (datumC + datumN3);
                        } else {
                            datum = half * (datumC + datumN4);
                        }
                    } else {
                        datum = datumC;
                    }
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ -sr, -dne, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ -dne, -sr, 0 };
                    }
                    vtx_tmp = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    if (this->hg->has_n3(hi) && this->hg->has_n4(hi)) {
                        vtx_tmp = third * (coordC + coordN3 + coordN4);
                    } else if (this->hg->has_n3(hi) || this->hg->has_n4(hi)) {
                        if (this->hg->has_n3(hi)) {
                            vtx_tmp = half * (coordC + coordN3);
                        } else {
                            vtx_tmp = half * (coordC + coordN4);
                        }
                    } else {
                        vtx_tmp = coordC;
                    }
                }
                this->vertex_push (vtx_tmp, this->vertexPositions);

                // NW
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n2(hi) && this->hg->has_n3(hi)) {
                        datum = third * (datumC + datumN2 + datumN3);
                    } else if (this->hg->has_n2(hi) || this->hg->has_n3(hi)) {
                        if (this->hg->has_n2(hi)) {
                            datum = half * (datumC + datumN2);
                        } else {
                            datum = half * (datumC + datumN3);
                        }
                    } else {
                        datum = datumC;
                    }
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ -sr, dne, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ -lr, 0, 0 };
                    }
                    vtx_tmp = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    if (this->hg->has_n2(hi) && this->hg->has_n3(hi)) {
                        vtx_tmp = third * (coordC + coordN2 + coordN3);
                    } else if (this->hg->has_n2(hi) || this->hg->has_n3(hi)) {
                        if (this->hg->has_n2(hi)) {
                            vtx_tmp = half * (coordC + coordN2);
                        } else {
                            vtx_tmp = half * (coordC + coordN3);
                        }
                    } else {
                        vtx_tmp = coordC;
                    }
                }
                this->vertex_push (vtx_tmp, this->vertexPositions);

                // N
                if (this->dataCoords == nullptr) {
                    if (this->hg->has_n2(hi) && this->hg->has_n1(hi)) {
                        datum = third * (datumC + datumN2 + datumN1);
                    } else if (this->hg->has_n2(hi) || this->hg->has_n1(hi)) {
                        if (this->hg->has_n2(hi)) {
                            datum = half * (datumC + datumN2);
                        } else {
                            datum = half * (datumC + datumN1);
                        }
                    } else {
                        datum = datumC;
                    }
                    if constexpr (A == sm::hexalign::point_up) {
                        crnr = lt * sm::vec<float>{ 0, lr, 0 };
                    } else {
                        crnr = lt * sm::vec<float>{ -dne, sr, 0 };
                    }
                    vtx_tmp = crnr + sm::vec<float>{ _x, _y, datum };
                } else {
                    if (this->hg->has_n2(hi) && this->hg->has_n1(hi)) {
                        vtx_tmp = third * (coordC + coordN2 + coordN1);
                    } else if (this->hg->has_n2(hi) || this->hg->has_n1(hi)) {
                        if (this->hg->has_n2(hi)) {
                            vtx_tmp = half * (coordC + coordN2);
                        } else {
                            vtx_tmp = half * (coordC + coordN1);
                        }
                    } else {
                        vtx_tmp = coordC;
                    }
                }
                this->vertex_push (vtx_tmp, this->vertexPositions);

                // From vtx_0,1,2 compute normal. This sets the correct normal, but note
                // that there is only one 'layer' of vertices; the back of the
                // HexGridVisual will be coloured the same as the front. To get lighting
                // effects to look really good, the back of the surface could need the
                // opposite normal.
                sm::vec<float> plane1 = vtx_1 - vtx_0;
                sm::vec<float> plane2 = vtx_2 - vtx_0;
                sm::vec<float> vnorm = plane2.cross (plane1);
                vnorm.renormalize();
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);

                // Usually seven vertices with the same colour, but if the hex is
                // marked, then three of the vertices are given the colour black,
                // marking the hex out visually.
                if (std::isnan(this->dcolour[hi])) {
                    this->vertex_push_colour (clr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                    this->vertex_push_colour (blkclr, this->vertexColors);
                } else {
                    this->vertex_push_colour (clr, this->vertexColors);
                    if (this->markedHexes.count(hi)) {
                        this->vertex_push_colour (blkclr, this->vertexColors);
                    } else {
                        this->vertex_push_colour (clr, this->vertexColors);
                    }

                    this->vertex_push_colour (clr, this->vertexColors);

                    if (this->markedHexes.count(hi)) {
                        this->vertex_push_colour (blkclr, this->vertexColors);
                    } else {
                        this->vertex_push_colour (clr, this->vertexColors);
                    }
                    this->vertex_push_colour (clr, this->vertexColors);
                    if (this->markedHexes.count(hi)) {
                        this->vertex_push_colour (blkclr, this->vertexColors);
                    } else {
                        this->vertex_push_colour (clr, this->vertexColors);
                    }
                    this->vertex_push_colour (clr, this->vertexColors);
                }

                // Define indices now to produce the 6 triangles in the hex
                this->indices.push_back (this->idx+1);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+2);

                this->indices.push_back (this->idx+2);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+3);

                this->indices.push_back (this->idx+3);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+4);

                this->indices.push_back (this->idx+4);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+5);

                this->indices.push_back (this->idx+5);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+6);

                this->indices.push_back (this->idx+6);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+1);

                this->idx += 7; // 7 vertices (each of 3 floats for x/y/z), 18 indices.
            }
        }

        // Show a Flat surface for the zero plane. Currently, this is expensively
        // plotting out all the hexes because that was easy. it could be simply a big
        // rectangle of two triangles.
        void computeZerogridIndices()
        {
            float sr = this->hg->get_sr();
            float dne = this->hg->get_d_to_ne();
            float lr = this->hg->get_lr();
            std::uint32_t nhex = this->hg->num();

            sm::vec<float> vtx_0, vtx_1, vtx_2;
            for (std::uint32_t hi = 0; hi < nhex; ++hi) {

                // z position is always 0
                float datum = 0.0f;
                // Use a single colour for the zero grid
                std::array<float, 3> clr = { .8f, .8f, .8f};

                // First push the 7 positions of the triangle vertices, starting with the centre
                this->vertex_push (this->hg->d_x[hi], this->hg->d_y[hi], datum, this->vertexPositions);

                // Use the centre position as the first location for finding the normal vector
                vtx_0 = sm::vec<float>{static_cast<float>(this->hg->d_x[hi]), static_cast<float>(this->hg->d_y[hi]), datum};
                // NE vertex
                this->vertex_push (this->hg->d_x[hi]+sr, this->hg->d_y[hi]+dne, datum, this->vertexPositions);
                vtx_1 = sm::vec<float>{static_cast<float>(this->hg->d_x[hi])+sr, static_cast<float>(this->hg->d_y[hi])+dne, datum};
                // SE vertex
                this->vertex_push (this->hg->d_x[hi]+sr, this->hg->d_y[hi]-dne, datum, this->vertexPositions);
                vtx_2 = sm::vec<float>{static_cast<float>(this->hg->d_x[hi])+sr, static_cast<float>(this->hg->d_y[hi])-dne, datum};
                // S
                this->vertex_push (this->hg->d_x[hi], this->hg->d_y[hi]-lr, datum, this->vertexPositions);
                // SW
                this->vertex_push (this->hg->d_x[hi]-sr, this->hg->d_y[hi]-dne, datum, this->vertexPositions);
                // NW
                this->vertex_push (this->hg->d_x[hi]-sr, this->hg->d_y[hi]+dne, datum, this->vertexPositions);
                // N
                this->vertex_push (this->hg->d_x[hi], this->hg->d_y[hi]+lr, datum, this->vertexPositions);

                // From vtx_0,1,2 compute normal. This sets the correct normal, but note
                // that there is only one 'layer' of vertices; the back of the
                // HexGridVisual will be coloured the same as the front. To get lighting
                // effects to look really good, the back of the surface could need the
                // opposite normal.
                sm::vec<float> plane1 = vtx_1 - vtx_0;
                sm::vec<float> plane2 = vtx_2 - vtx_0;
                sm::vec<float> vnorm = plane2.cross (plane1);
                vnorm.renormalize();
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);
                this->vertex_push (vnorm, this->vertexNormals);

                // Seven vertices with the same colour
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);
                this->vertex_push_colour (clr, this->vertexColors);

                // Define indices now to produce the 6 triangles in the hex
                this->indices.push_back (this->idx+1);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+2);

                this->indices.push_back (this->idx+2);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+3);

                this->indices.push_back (this->idx+3);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+4);

                this->indices.push_back (this->idx+4);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+5);

                this->indices.push_back (this->idx+5);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+6);

                this->indices.push_back (this->idx+6);
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+1);

                this->idx += 7; // 7 vertices (each of 3 floats for x/y/z), 18 indices.
            }
        }

        //! How to render the hexes. Triangles are faster, HexInterp allows you to see
        //! the scale of the hexes in your sim
        HexVisMode hexVisMode = HexVisMode::HexInterp;

    protected:
        //! The hexgrid to visualize. This is not expected to change (update methods may
        //! assume the hexgrid has remained unaltered)
        const sm::hexgrid<T, A>* hg;
    };

} // namespace mplot
