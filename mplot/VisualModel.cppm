/*!
 * \file
 *
 * Declares a VisualModel base class to hold the vertices that make up some individual model object
 * that can be part of an OpenGL scene.
 *
 * GL function calls are added in VisualModel.h
 *
 * \author Seb James
 * \date March 2025
 */
module;

#if defined __gl3_h_ || defined __gl_h_
// GL headers have been externally included
#else
# include <mplot/glad/gl.h>
#endif

#include <cstdint>
#include <type_traits>
#include <iostream>
#include <vector>
#include <array>
#include <algorithm>
#include <iterator>
#include <string>
#include <memory>
#include <functional>
#include <cstddef>
#include <cmath>
#include <bitset>
#include <map>
#include <set>
#include <tuple>

export module mplot.visualmodel;

export import sm.mathconst;
import sm.geometry;
import sm.geometry_polyhedra;
export import sm.quaternion;
export import sm.mat;
export import sm.vec;
export import sm.vvec;
export import sm.interval;
import sm.algo;
import sm.flags;
import sm.base64;

// Need to import common here
export import mplot.gl.version;
export import mplot.visualcommon;
export import mplot.visualresources;
export import mplot.visualtextmodel;
export import mplot.colour;
import mplot.gl.util;
import mplot.tools;

export import :navmesh;

export namespace mplot
{
    union float_bytes // for gltf output
    {
        float f;
        std::uint8_t bytes[sizeof(float)];
    };

    /*!
     * An OpenGL model class
     *
     * This class is the 'OpenGL model' class. It has the common code to create the vertices for
     * some individual OpenGL model which is to be rendered in a 3-D scene.
     *
     * Some OpenGL models are derived directly from VisualModel; see for example mplot::CoordArrows.
     *
     * Other models in mathplot are derived via mplot::VisualDataModel, which adds a common
     * mechanism for managing the data which is to be visualised by the final 'Visual' object (such
     * as mplot::HexGridVisual or mplot::ScatterVisual)
     *
     * This class contains some common 'object primitives' code, such as computeSphere and
     * computeCone, which compute the vertices that will make up sphere and cone, respectively.
     */
    template <std::int32_t glver = mplot::gl::version_4_1>
    struct VisualModel
    {
        VisualModel() {}
        VisualModel (const sm::vec<float> _offset) { this->viewmatrix.translate (_offset); }

        //! destroy gl buffers in the deconstructor
        virtual ~VisualModel() // clang gives -Wdelete-non-abstract-non-virtual-dtor without virtual
        {
            // Explicitly clear owned VisualTextModels
            this->texts.clear();
            if (this->vbos != nullptr) {
                GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);
                if (glfn) {
                    glfn->DeleteBuffers (this->numVBO, this->vbos.get());
                    glfn->DeleteVertexArrays (1, &this->vao);
                }
            }
        }

        //! Common code to call after the vertices have been set up. GL has to have been initialised.
        void postVertexInit()
        {
            if (this->parentVis == std::numeric_limits<std::uint32_t>::max()) {
                throw std::runtime_error ("parentVis is unset");
            }
            GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);

            // Do gl memory allocation of vertex array once only
            if (this->vbos == nullptr) {
                // Create vertex array object
                glfn->GenVertexArrays (1, &this->vao); // Safe for OpenGL 4.4-
            }
            glfn->BindVertexArray (this->vao);

            // Create the vertex buffer objects (once only)
            if (this->vbos == nullptr) {
                this->vbos = std::make_unique<std::uint32_t[]>(this->numVBO);
                glfn->GenBuffers (this->numVBO, this->vbos.get()); // OpenGL 4.4- safe
            }

            // Set up the indices buffer - bind and buffer the data in this->indices
            glfn->BindBuffer (GL_ELEMENT_ARRAY_BUFFER, this->vbos[this->idxVBO]);

            std::size_t sz = this->indices.size() * sizeof(std::uint32_t);
            glfn->BufferData (GL_ELEMENT_ARRAY_BUFFER, sz, this->indices.data(), GL_STATIC_DRAW);

            // Binds data from the "C++ world" to the OpenGL shader world for
            // "position", "normalin" and "color"
            // (bind, buffer and set vertex array object attribute)
            this->setupVBO (this->vbos[this->posnVBO], this->vertexPositions, visgl::posnLoc, 3);
            this->setupVBO (this->vbos[this->normVBO], this->vertexNormals, visgl::normLoc, 3);
            this->setupVBO (this->vbos[this->colVBO], this->vertexColors, visgl::colLoc, this->ncol);

            // Unbind only the vertex array (not the buffers, that causes GL_INVALID_ENUM errors)
            glfn->BindVertexArray(0); // carefully unbind and rebind
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);

            if (this->flags.test (vm_bools::instanced)) {
                // Here, we cause the SSBOs to be intialized if they haven't already, and we reserve
                // some space in the SSBOs for *this model*
                this->instance_start = mplot::VisualResources<glver>::i().init_instance_ssbo (this->parentVis, this->max_instances);
                if (this->instance_start == std::numeric_limits<std::uint32_t>::max()) {
                    throw std::runtime_error ("Failed to reserve space in SSBO");
                }
            }

            /*
             * Now do the same for the bounding box
             */
            if (this->flags.test (vm_bools::compute_bb)) {

                if (this->vbos_bb == nullptr) { glfn->GenVertexArrays (1, &this->vao_bb); }
                glfn->BindVertexArray (this->vao_bb);

                // Create the vertex buffer objects (once only)
                if (this->vbos_bb == nullptr) {
                    this->vbos_bb = std::make_unique<std::uint32_t[]>(this->numVBO);
                    glfn->GenBuffers (this->numVBO, this->vbos_bb.get());
                }

                // Set up the indices buffer - bind and buffer the data in this->indices
                glfn->BindBuffer (GL_ELEMENT_ARRAY_BUFFER, this->vbos_bb[this->idxVBO]);

                std::size_t sz = this->indices_bb.size() * sizeof(std::uint32_t);
                glfn->BufferData (GL_ELEMENT_ARRAY_BUFFER, sz, this->indices_bb.data(), GL_STATIC_DRAW);

                // Binds data from the "C++ world" to the OpenGL shader world for
                // "position", "normalin" and "color"
                // (bind, buffer and set vertex array object attribute)
                this->setupVBO (this->vbos_bb[this->posnVBO], this->vpos_bb, visgl::posnLoc, 3);
                this->setupVBO (this->vbos_bb[this->normVBO], this->vnorm_bb, visgl::normLoc, 3);
                this->setupVBO (this->vbos_bb[this->colVBO], this->vcol_bb, visgl::colLoc, this->ncol);

                // Unbind only the vertex array (not the buffers, that causes GL_INVALID_ENUM errors)
                glfn->BindVertexArray(0); // carefully unbind and rebind
                mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
            }

            this->flags.set (vm_bools::postVertexInitRequired, false);
        }

        //! Initialize vertex buffer objects and vertex array object. Empty for 'text only' VisualModels.
        virtual void initializeVertices() {};
        /*!
         * Helper to make a VisualTextModel and set its parent so it is ready for use.
         *
         * You could write it out explicitly as:
         *
         * std::unique_ptr<mplot::VisualTextModel<glver>> vtm1 = this->makeVisualTextModel (tfca);
         *
         * Or use auto to help:
         *
         * auto vtm1 = this->makeVisualTextModel (tfca);
         *
         * See GraphVisual.h for examples.
         */
        std::unique_ptr<mplot::VisualTextModel<glver>> makeVisualTextModel(const mplot::TextFeatures& tf)
        {
            auto tmup = std::make_unique<mplot::VisualTextModel<glver>> (tf);
            tmup->set_parent (this->parentVis);
            return tmup;
        }

        /*!
         * Add a text label to the model at location (within the model coordinates)
         * toffset. Return the text geometry of the added label so caller can place
         * associated text correctly.  Control font size, resolution, colour and font
         * face with TextFeatures tf.
         */
        mplot::TextGeometry addLabel (const std::string& _text,
                                      const sm::vec<float, 3>& _toffset,
                                      const mplot::TextFeatures& tf = mplot::TextFeatures())
        {
            if (mplot::VisualResources<glver>::i().get_tprog (this->parentVis) == 0) {
                throw std::runtime_error ("No text shader prog. Did your VisualModel-derived class set it up?");
            }

            mplot::VisualResources<glver>::i().setContext (this->parentVis); // For VisualTextModel

            auto tmup = this->makeVisualTextModel (tf);

            if (tf.centre_horz == true) {
                mplot::TextGeometry tg = tmup->getTextGeometry(_text);
                sm::vec<float, 3> centred_locn = _toffset;
                centred_locn[0] -= tg.half_width();
                tmup->setupText (_text, centred_locn + this->viewmatrix.translation(), tf.colour);
            } else {
                tmup->setupText (_text, _toffset + this->viewmatrix.translation(), tf.colour);
            }

            this->texts.push_back (std::move(tmup));

            // As this is a setup function, release the context
            mplot::VisualResources<glver>::i().releaseContext();

            return this->texts.back()->getTextGeometry();
        }

        /*!
         * Add a text label, with given offset _toffset and the specified tf. The
         * reference to a pointer, tm, allows client code to change the text of the
         * VisualTextModel as necessary, after the label has been added.
         */
        mplot::TextGeometry addLabel (const std::string& _text,
                                      const sm::vec<float, 3>& _toffset,
                                      mplot::VisualTextModel<glver>*& tm,
                                      const mplot::TextFeatures& tf = mplot::TextFeatures())
        {
            if (mplot::VisualResources<glver>::i().get_tprog (this->parentVis) == 0) {
                throw std::runtime_error ("No text shader prog. Did your VisualModel-derived class set it up?");
            }

            mplot::VisualResources<glver>::i().setContext (this->parentVis); // For VisualTextModel

            auto tmup = this->makeVisualTextModel (tf);

            if (tf.centre_horz == true) {
                mplot::TextGeometry tg = tmup->getTextGeometry(_text);
                sm::vec<float, 3> centred_locn = _toffset;
                centred_locn[0] -= tg.half_width();
                tmup->setupText (_text, centred_locn + this->viewmatrix.translation(), tf.colour);
            } else {
                tmup->setupText (_text, _toffset + this->viewmatrix.translation(), tf.colour);
            }

            this->texts.push_back (std::move(tmup));
            tm = this->texts.back().get();

            // As this is a setup function, release the context
            mplot::VisualResources<glver>::i().releaseContext();

            return this->texts.back()->getTextGeometry();
        }

        void setSceneMatrixTexts (const sm::mat<float, 4>& sv)
        {
            auto ti = this->texts.begin();
            while (ti != this->texts.end()) { (*ti)->setSceneMatrix (sv); ti++; }
        }

        void setSceneTranslationTexts (const sm::vec<float>& v0)
        {
            auto ti = this->texts.begin();
            while (ti != this->texts.end()) { (*ti)->setSceneTranslation (v0); ti++; }
        }

        void setViewRotationTexts (const sm::quaternion<float>& r)
        {
            // When rotating a model that contains texts, we need to rotate the scene
            // for the texts and also inverse-rotate the view of the texts.
            auto ti = this->texts.begin();
            while (ti != this->texts.end()) {
                // Rotate the scene. Note this won't work if the VisualModel has a
                // translation away from the origin.
                (*ti)->setSceneRotation (r); // Need this to rotate about _offset. BUT the
                                             // translation is already there in the text,
                                             // but in the MODEL view.

                // Rotate the view of the text an opposite amount, to keep it facing forwards
                (*ti)->setViewRotation (r.invert());
                ti++;
            }
        }

        void addViewRotationTexts (const sm::quaternion<float>& r)
        {
            auto ti = this->texts.begin();
            while (ti != this->texts.end()) { (*ti)->addViewRotation (r); ti++; }
        }

        //! Process vertices and find the bounding box
        void update_bb()
        {
            if (this->flags.test (vm_bools::compute_bb) == false) { return; }

            if (this->vertexPositions.size() % 3 != 0) {
                throw std::runtime_error ("VisualModelBase: vertexPositions size is not divisible by 3");
            }
            this->bb.search_init();
            for (std::size_t i = 0; i < this->vertexPositions.size(); i += 3) {
                this->bb.update (sm::vec<float>{ vertexPositions[i], vertexPositions[i+1], vertexPositions[i+2] });
            }
            // Construct the half-extent axis vectors, too.
            const sm::vec<float> bb_ext = this->bb.span() / 2.0f;
            this->bb_x = { bb_ext[0], 0, 0 }; // i.e. bb_ext[0] * sm::vec<>::ux();
            this->bb_y = { 0, bb_ext[1], 0 };
            this->bb_z = { 0, 0, bb_ext[2] };

            // After finding the bounding box, make up the vertices to display it:
            this->computeBoundingBox();
        }

        /*!
         * Re-initialize the buffers. Client code might have appended to
         * vertexPositions/Colors/Normals and indices before calling this method.
         */
        void reinit_buffers()
        {
            GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);

            mplot::VisualResources<glver>::i().setContext (this->parentVis);
            if (this->flags.test (vm_bools::postVertexInitRequired) == true) { this->postVertexInit(); }

            // Now re-set up the VBOs
            glfn->BindVertexArray (this->vao);                                    // carefully unbind and rebind
            glfn->BindBuffer (GL_ELEMENT_ARRAY_BUFFER, this->vbos[this->idxVBO]);  // carefully unbind and rebind

            std::size_t sz = this->indices.size() * sizeof(std::uint32_t);
            glfn->BufferData (GL_ELEMENT_ARRAY_BUFFER, sz, this->indices.data(), GL_STATIC_DRAW);
            this->setupVBO (this->vbos[this->posnVBO], this->vertexPositions, visgl::posnLoc, 3);
            this->setupVBO (this->vbos[this->normVBO], this->vertexNormals, visgl::normLoc, 3);
            this->setupVBO (this->vbos[this->colVBO], this->vertexColors, visgl::colLoc, this->ncol);

            glfn->BindVertexArray(0);                                // carefully unbind and rebind
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);  // carefully unbind and rebind

            // Optional bounding box
            if (this->flags.test (vm_bools::compute_bb)) {
                glfn->BindVertexArray (this->vao_bb);
                glfn->BindBuffer (GL_ELEMENT_ARRAY_BUFFER, this->vbos_bb[this->idxVBO]);

                std::size_t sz = this->indices_bb.size() * sizeof(std::uint32_t);
                glfn->BufferData (GL_ELEMENT_ARRAY_BUFFER, sz, this->indices_bb.data(), GL_STATIC_DRAW);
                this->setupVBO (this->vbos_bb[this->posnVBO], this->vpos_bb, visgl::posnLoc, 3);
                this->setupVBO (this->vbos_bb[this->normVBO], this->vnorm_bb, visgl::normLoc, 3);
                this->setupVBO (this->vbos_bb[this->colVBO], this->vcol_bb, visgl::colLoc, this->ncol);

                glfn->BindVertexArray(0);
                mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
            }
        }

        //! reinit ONLY vertexColors buffer
        void reinit_colour_buffer()
        {
            mplot::VisualResources<glver>::i().setContext (this->parentVis);
            if (this->flags.test (vm_bools::postVertexInitRequired) == true) { this->postVertexInit(); }
            GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);
            // Now re-set up the VBOs
            glfn->BindVertexArray (this->vao);  // carefully unbind and rebind
            this->setupVBO (this->vbos[this->colVBO], this->vertexColors, visgl::colLoc, this->ncol);
            glfn->BindVertexArray(0);  // carefully unbind and rebind
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
        }

        void clearTexts() { this->texts.clear(); }

        //! Clear out the model, *including text models*
        void clear()
        {
            this->vertexPositions.clear();
            this->vertexNormals.clear();
            this->vertexColors.clear();
            this->indices.clear();
            this->clearTexts();
            this->idx = 0u;
            // Clear bounding box
            this->vpos_bb.clear();
            this->vnorm_bb.clear();
            this->vcol_bb.clear();
            this->indices_bb.clear();
            this->idx_bb = 0u;

            this->reinit_buffers();
        }

        //! Re-create the model - called after updating data
        void reinit()
        {
            mplot::VisualResources<glver>::i().setContext (this->parentVis);
            // Fixme: Better not to clear, then repeatedly pushback here:
            this->vertexPositions.clear();
            this->vertexNormals.clear();
            this->vertexColors.clear();
            this->indices.clear();

            // Clear any bounding box too
            this->vpos_bb.clear();
            this->vnorm_bb.clear();
            this->vcol_bb.clear();
            this->indices_bb.clear();
            this->idx_bb = 0u;

            // NB: Do NOT call clearTexts() here! We're only updating the model itself.
            this->idx = 0u;
            this->initializeVertices();
            // Add additional meshgroups
            for (auto mg : this->extra_meshgroups) { this->computeMeshgroup (mg); }
            this->update_bb();
            this->reinit_buffers();
        }

        /*!
         * For some models it's important to clear the texts when reinitialising. This is NOT the
         * same as VisualModel::clear() followed by initializeVertices(). For the same effect, you
         * can call clearTexts() then reinit().
         */
        void reinit_with_clearTexts()
        {
            mplot::VisualResources<glver>::i().setContext (this->parentVis);
            this->vertexPositions.clear();
            this->vertexNormals.clear();
            this->vertexColors.clear();
            this->indices.clear();

            this->clearTexts();
            this->idx = 0u;

            // Clear any bounding box too
            this->vpos_bb.clear();
            this->vnorm_bb.clear();
            this->vcol_bb.clear();
            this->indices_bb.clear();
            this->idx_bb = 0u;

            this->initializeVertices();
            for (auto mg : this->extra_meshgroups) { this->computeMeshgroup (mg); }
            this->update_bb();
            this->reinit_buffers();
        }

        void reserve_vertices (std::size_t n_vertices)
        {
            this->vertexPositions.reserve (3u * n_vertices);
            this->vertexNormals.reserve (3u * n_vertices);
            this->vertexColors.reserve (this->ncol * n_vertices);
            this->indices.reserve (6u * n_vertices);
        }

        // Make a hash of vertexPositions, etc as an identifier for this model. The hash identifies
        // the model's mesh geometry for NavMesh and so the vertexColors are not important.
        std::size_t hash() const
        {
            std::size_t h = 17;
            for (std::size_t i = 0u; i < this->vertexPositions.size(); ++i) {
                h = (h << 5) - 1 + std::hash<float>{}(this->vertexPositions[i]);
            }
            for (std::size_t i = 0u; i < this->vertexNormals.size(); ++i) {
                h = (h << 5) - 1 + std::hash<float>{}(this->vertexNormals[i]);
            }
            for (std::size_t i = 0u; i < this->indices.size(); ++i) {
                h = (h << 5) - 1 + std::hash<std::uint32_t>{}(this->indices[i]);
            }
            return h;
        }

        // Get a single position from vertexPositions, using the index into the vector<vec>
        // interpretation of vertexPositions
        sm::vec<float, 3> get_position (const std::uint32_t vec_idx) const
        {
            auto vp = reinterpret_cast<const std::vector<sm::vec<float, 3>>*>(&this->vertexPositions);
            return (*vp)[vec_idx];
        }

        // Get a single normal from vertexNormals, using the index into the vector<vec>
        // interpretation of vertexNormals
        sm::vec<float, 3> get_normal (const std::uint32_t vec_idx) const
        {
            auto vn = reinterpret_cast<const std::vector<sm::vec<float, 3>>*>(&this->vertexNormals);
            return (*vn)[vec_idx];
        }

        // Get the area of the triangle whose start index is vec_idx
        float get_area (const std::uint32_t vec_idx0, const std::uint32_t vec_idx1, const std::uint32_t vec_idx2) const
        {
            auto vp = reinterpret_cast<const std::vector<sm::vec<float, 3>>*>(&this->vertexPositions);
            auto t0 = (*vp)[vec_idx0];
            auto t1 = (*vp)[vec_idx1];
            auto t2 = (*vp)[vec_idx2];
            return sm::geometry::tri_area (t0, t1, t2);
        }

        /**
         * Neighbour vertex mesh code.
         */

        // Our navigation mesh data struct
        std::unique_ptr<mplot::NavMesh> navmesh;

        void build_navmesh()
        {
            constexpr bool debug_mn = false;
            if constexpr (debug_mn) { std::cout << __func__ << " called" << std::endl; }

            if (!this->navmesh) { return; }

            // Copy the bounding box
            navmesh->bb = this->bb;

            // Treat vertexPositions as a vector of vec:
            auto vp = reinterpret_cast<const std::vector<sm::vec<float, 3>>*>(&this->vertexPositions);

            std::uint32_t vps = vp->size();
            std::unordered_map<sm::vec<float, 3>, std::set<std::uint32_t>, sm::vec<float, 3>::hash> equiv_v;
            std::uint32_t i = 0;
            for (auto p : *vp) { equiv_v[p].insert (i++); }
            std::map<std::uint32_t, std::set<std::uint32_t>> equiv;
            for (auto e : equiv_v) { equiv[*e.second.begin()] = e.second; }
            if constexpr (debug_mn) {
                for (auto e : equiv) {
                    std::cout << "build_navmesh: equiv[" << e.first << "] = ";
                    for (auto idx : e.second) {  std::cout << idx << ","; }
                    std::cout << std::endl;
                }
                std::cout << "build_navmesh: Populated equiv which has " << equiv.size() << " vvecs" << std::endl;
            }

            // Make inverse of equiv to translate from original (indices, vertexPositions) index to
            // new topographic mesh index
            sm::vvec<std::uint32_t> navmesh_idx (vps, 0);
            std::uint32_t vcount = 0;
            i = 0;
            for (auto eqs : equiv) {
                vcount += eqs.second.size();
                for (auto ev : eqs.second) {
                    if constexpr (debug_mn) {
                        std::cout << "build_navmesh: set navmesh_idx[" << ev << "] = " << i << std::endl;
                    }
                    navmesh_idx[ev] = i;
                }
                ++i;
            }
            if constexpr (debug_mn) { std::cout << "build_navmesh: Created equiv inverse" << std::endl; }

            if (vcount != vps) {
                std::cout << "build_navmesh: WARNING: Vertex count from equiv is " << vcount
                          << " which should (but does not) equal " << vps << std::endl;
            }

            // Can now populate vertex, a vector of coordinates, if required, or simply access (*vp)
            // as needed using equiv.first
            navmesh->vertex.resize (equiv.size(), mesh::vertex{});
            i = 0;
            for (auto eq : equiv) {
                navmesh->vertex[i++] = { (*vp)[eq.first], std::numeric_limits<std::uint32_t>::max() };
            }

            // We're turing a triangle mesh into a navmesh. Don't know what to do if there are stray vertices.
            if (this->indices.size() % 3u != 0u) {
                throw std::runtime_error ("Uh oh, indices size not divisible by 3!!!! Call the cops!");
            }

            // Lastly, generate edges. For which we require use of indices, which is expressed in
            // terms of the old indices. That lookup is navmesh_idx.
            for (std::uint32_t i = 0; i < this->indices.size(); i += 3) {

                // Add three halfedges for the triangle
                const std::uint32_t hesz = navmesh->halfedge.size();
                const std::uint32_t he0 = hesz;
                const std::uint32_t he1 = hesz + 1;
                const std::uint32_t he2 = hesz + 2;

                if constexpr (debug_mn) {
                    std::cout << "setting halfedge["<< he0 << "]  to { {"
                              << navmesh_idx[indices[i]] << ", " << navmesh_idx[indices[i + 1]]
                              << "}, nullptr, " << he1 << ", " << he2 << " }" << std::endl;

                    std::cout << "setting halfedge[" << he1 << "]  to { {"
                              << navmesh_idx[indices[i + 1]] << ", " << navmesh_idx[indices[i + 2]]
                              << "}, nullptr, " << he2 << ", " << he0 << " }" << std::endl;

                    std::cout << "setting halfedge[" << he2 << "]  to { {"
                              << navmesh_idx[indices[i + 2]] << ", " << navmesh_idx[indices[i]]
                              << "}, nullptr, " << he0 << ", " << he1 << " }" << std::endl;
                }

                navmesh->halfedge.resize (hesz + 3, {});

                // Now, could also try to identify LINES
                navmesh->halfedge[he0] = { {navmesh_idx[indices[i    ]], navmesh_idx[indices[i + 1]]}, std::numeric_limits<std::uint32_t>::max(), he1, he2, 0u };
                navmesh->halfedge[he1] = { {navmesh_idx[indices[i + 1]], navmesh_idx[indices[i + 2]]}, std::numeric_limits<std::uint32_t>::max(), he2, he0, 0u };
                navmesh->halfedge[he2] = { {navmesh_idx[indices[i + 2]], navmesh_idx[indices[i    ]]}, std::numeric_limits<std::uint32_t>::max(), he0, he1, 0u };

                if constexpr (debug_mn) {
                    std::cout << "halfedge["<< hesz << "] contains: vi:"
                              <<  navmesh->halfedge[hesz].vi
                              << ", twin:" << navmesh->halfedge[hesz].twin
                              << ", next:" << navmesh->halfedge[hesz].next
                              << ", prev:" << navmesh->halfedge[hesz].prev << std::endl;
                }
                // A face contains just the first half edge index
                mesh::face<> t = { he0 };

                // The normal vector for this triangle could be obtained from the mesh normals, but
                // we can't trust them (though they're easy to get, as we're dealing with indices
                // already). However, use this to ensure that our triangle indices order is in
                // agreement with mesh normal as far as direction goes.
                sm::vec<float> tn = this->get_normal (indices[i]) + this->get_normal (indices[i + 1]) + this->get_normal (indices[i + 2]) ;
                tn.renormalize();

                // Compute trinorm as well and compare with the one from the mesh - perhaps it's
                // different? We really want the right normal.
                const sm::vec<float>& tv0 = navmesh->vertex[navmesh_idx[indices[i]]].p;
                const sm::vec<float>& tv1 = navmesh->vertex[navmesh_idx[indices[i + 1]]].p;
                const sm::vec<float>& tv2 = navmesh->vertex[navmesh_idx[indices[i + 2]]].p;
                sm::vec<float> nx = (tv1 - tv0);
                sm::vec<float> ny = (tv2 - tv0);
                sm::vec<float> n = nx.cross (ny);
                n.renormalize();

                // Check rotational sense of triangles
                if (n.dot (tn) < 0.0f) {
                    std::cout << "Swap order of triangle with he " << he0 << std::endl;
                    // Swap first and last half edge
                    navmesh->halfedge[he0].vi.rotate();
                    navmesh->halfedge[he1].vi.rotate();
                    navmesh->halfedge[he2].vi.rotate();
                }
                navmesh->triangles.push_back (t);
            }
            if constexpr (debug_mn) {
                std::cout << "build_navmesh: Created triangles (" << navmesh->halfedge.size() << " halfedges)" << std::endl;
            }

            navmesh->compute_neighbour_relations(); // finds the halfedge twins
        }

        /*!
         * Post-process vertices to generate a neighbour relationship mesh suitable for navigation.
         *
         * \param navmesh_dir The directory into which to store/read the navmesh data file.
         */
        void make_navmesh (std::string navmesh_dir = "")
        {
            if (this->navmesh) { return; } // already made it

            if (this->flags.test (vm_bools::compute_bb) == false) {
                throw std::runtime_error ("make_navmesh requires compute_bb flag to be true");
            }
            this->update_bb();

            // Create a new navmesh
            this->navmesh = std::make_unique<mplot::NavMesh>();

            // Have we got a pre-computed navmesh file for the halfedge twin relationships?
            std::uint64_t h = this->hash();
            if (navmesh_dir.empty()) {
                navmesh_dir = mplot::tools::getTmpPath();
            } else {
                if (navmesh_dir.back() != '/') { navmesh_dir += "/"; }
            }
            std::string filename = navmesh_dir + std::string("navmesh_") + std::to_string (h);
            std::string filename_pre_boundary = filename + ".pre";

            constexpr bool just_mark = true;
            if (mplot::tools::fileExists (filename)) {
                this->navmesh->load (filename);
                std::cout << "Full test...\n";
                this->navmesh->test();

            } else if (mplot::tools::fileExists (filename_pre_boundary)) {
                std::cout << "Pre-boundary navmesh\n";
                this->navmesh->load (filename_pre_boundary);
                this->navmesh->add_boundary_halfedges();
                this->navmesh->test (just_mark);
                this->navmesh->save (filename);
            } else {
                std::cout << "Building NavMesh to save into file " << filename << std::endl;
                this->build_navmesh();
                this->navmesh->save (filename_pre_boundary);
                this->navmesh->add_boundary_halfedges();
                this->navmesh->test (just_mark);
                this->navmesh->save (filename);
            }
        }

        /**
         * End neighbour vertex mesh code
         */

        /*!
         * A function to call initialiseVertices and postVertexInit after any necessary attributes
         * have been set (see, for example, setting the colour maps up in VisualDataModel).
         */
        void finalize()
        {
            mplot::VisualResources<glver>::i().setContext (this->parentVis); // need context? yes for text.
            this->initializeVertices();
            for (auto mg : this->extra_meshgroups) { this->computeMeshgroup (mg); }
            this->update_bb();
            this->flags.set (vm_bools::postVertexInitRequired, true);
            // Release context after creating and finalizing this VisualModel. On Visual::render(),
            // context will be re-acquired.
            mplot::VisualResources<glver>::i().releaseContext();
        }

        static constexpr bool debug_render = false;
        //! Render the VisualModel. Note that it is assumed that the OpenGL context has been
        //! obtained by the parent Visual::render call.
        virtual void render() // not final
        {
            if (this->hidden() == true) { return; }

            // Execute post-vertex init at render, as GL should be available.
            if (this->flags.test (vm_bools::postVertexInitRequired) == true) { this->postVertexInit(); }

            std::int32_t prev_shader = 0;

            GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);
            glfn->GetIntegerv (GL_CURRENT_PROGRAM, &prev_shader);
            // Ensure the correct program is in play for this VisualModel
            std::uint32_t gprog = mplot::VisualResources<glver>::i().get_gprog (this->parentVis);
            glfn->UseProgram (gprog);

            if (!this->indices.empty()) {

                // glPolygonMode is OpenGL only and not supported on GL ES
                if constexpr (mplot::gl::version::gles (glver) == false) {
                    // Enable/disable wireframe mode per-model on each render call
                    if (this->flags.test (vm_bools::wireframe)) {
                        glfn->PolygonMode (GL_FRONT_AND_BACK, GL_LINE);
                    } else {
                        glfn->PolygonMode (GL_FRONT_AND_BACK, GL_FILL);
                    }
                }

                // It is only necessary to bind the vertex array object before rendering
                // (not the vertex buffer objects)
                glfn->BindVertexArray (this->vao);

                // Pass this->float to GLSL so the model can have an alpha value.
                std::int32_t loc_a = glfn->GetUniformLocation (gprog, static_cast<const char*>("alpha"));
                if (loc_a != -1) { glfn->Uniform1f (loc_a, this->alpha); }

                std::int32_t loc_gr = glfn->GetUniformLocation (gprog, static_cast<const char*>("greyscale"));
                if (loc_gr != -1) { glfn->Uniform1i (loc_gr, (this->flags.test (vm_bools::greyscale) ? 1 : 0)); }

                std::int32_t loc_gam = glfn->GetUniformLocation (gprog, static_cast<const char*>("gamma"));
                if (loc_gam != -1) { glfn->Uniform1f (loc_gam, this->gamma); }

                // The scene-view matrix
                std::int32_t loc_v = glfn->GetUniformLocation (gprog, static_cast<const char*>("v_matrix"));
                if (loc_v != -1) { glfn->UniformMatrix4fv (loc_v, 1, GL_FALSE, this->scenematrix.arr.data()); }

                // the model-view matrix
                std::int32_t loc_m = glfn->GetUniformLocation (gprog, static_cast<const char*>("m_matrix"));
                if (loc_m != -1) { glfn->UniformMatrix4fv (loc_m, 1, GL_FALSE, this->viewmatrix.arr.data()); }

                // the instance scaling matrix (applied to all instances)
                std::int32_t loc_s = glfn->GetUniformLocation (gprog, static_cast<const char*>("s_matrix"));
                if (loc_s != -1) { glfn->UniformMatrix4fv (loc_s, 1, GL_FALSE, this->instscale.arr.data()); }

                if constexpr (debug_render) {
                    std::cout << "VisualModel::render: scenematrix:\n" << this->scenematrix << std::endl;
                    std::cout << "VisualModel::render: model viewmatrix:\n" << this->viewmatrix << std::endl;
                }

                // Draw the triangles
                std::int32_t loc_is = glfn->GetUniformLocation (gprog, static_cast<const char*>("instance_start"));
                std::int32_t loc_ic = glfn->GetUniformLocation (gprog, static_cast<const char*>("instance_count"));
                std::int32_t loc_ipc = glfn->GetUniformLocation (gprog, static_cast<const char*>("instparam_count"));
                if (this->flags.test (vm_bools::instanced)) {
                    if (loc_is != -1) { glfn->Uniform1i (loc_is, this->instance_start); }
                    if (loc_ic != -1) { glfn->Uniform1i (loc_ic, this->instance_count); }
                    if (loc_ipc != -1) { glfn->Uniform1i (loc_ipc, this->instparam_count); }
                    glfn->DrawElementsInstanced (GL_TRIANGLES, static_cast<std::uint32_t>(this->indices.size()), GL_UNSIGNED_INT, 0, this->instance_count);
                } else {
                    if (loc_is != -1) { glfn->Uniform1i (loc_is, -1); }
                    if (loc_ic != -1) { glfn->Uniform1i (loc_ic, -1); }
                    glfn->DrawElements (GL_TRIANGLES, static_cast<std::uint32_t>(this->indices.size()), GL_UNSIGNED_INT, 0);
                }

                // Unbind the VAO
                glfn->BindVertexArray(0);

                // Do the bounding box optionally
                if (this->flags.test (vm_bools::compute_bb) && this->flags.test (vm_bools::show_bb) && !this->indices_bb.empty()) {
                    glfn->BindVertexArray (this->vao_bb);
                    glfn->DrawElements (GL_TRIANGLES, static_cast<std::uint32_t>(this->indices_bb.size()), GL_UNSIGNED_INT, 0);
                    glfn->BindVertexArray(0);
                }
            }
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);

            // Now render any VisualTextModels
            if constexpr (mplot::gl::version::gles (glver) == false) {
                glfn->PolygonMode (GL_FRONT_AND_BACK, GL_FILL);
            }
            auto ti = this->texts.begin();
            while (ti != this->texts.end()) { (*ti)->render(); ti++; }

            glfn->UseProgram (prev_shader);
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
        }

        //! Setter for the viewmatrix
        void setViewMatrix (const sm::mat<float, 4>& mv) { this->viewmatrix = mv; }
        //! And a getter
        sm::mat<float, 4> getViewMatrix() const { return this->viewmatrix; }
        //! Pre or post-multiply
        void postmultViewMatrix (const sm::mat<float, 4>& m) { this->viewmatrix = this->viewmatrix * m; }
        void premultViewMatrix (const sm::mat<float, 4>& m) { this->viewmatrix = m * this->viewmatrix; }

        //! Scale the viewmatrix (this allows you to 'zoom' your model)
        void scaleViewMatrix (const float by) { this->viewmatrix.scale (by); }
        //! Apply a scaling as a pre-multiplication, rather than a post multiplication
        void prescaleViewMatrix (const float by)
        {
            sm::mat<float, 4> sc = sm::mat<float, 4>::identity();
            sc.scale (by);
            this->viewmatrix = sc * this->viewmatrix;
        }

        //! An alias for scaleViewMatrix
        void set_zoom (const float factor) { this->viewmatrix.scale (factor); }

        //! Reflect your model left to right (across the y-z plane through the origin)
        void reflect_x()
        {
            this->postmultViewMatrix (sm::mat<float, 4>::reflection (sm::vec<float, 3>{}, sm::vec<float, 3>::ux()));
        }

        //! Reflect your model up/down (across the x-z plane through the origin)
        void reflect_y()
        {
            this->postmultViewMatrix (sm::mat<float, 4>::reflection (sm::vec<float, 3>{}, sm::vec<float, 3>::uy()));
        }

        void reflect_z()
        {
            this->postmultViewMatrix (sm::mat<float, 4>::reflection (sm::vec<float, 3>{}, sm::vec<float, 3>::uz()));
        }

        //! When setting the scene matrix, also have to set the text's scene matrices.
        void setSceneMatrix (const sm::mat<float, 4>& sv)
        {
            this->scenematrix = sv;
            this->setSceneMatrixTexts (sv);
        }

        //! Set a translation into the scene and into any child texts
        template <std::size_t N = 3> requires (N == 3) || (N == 4)
        void setSceneTranslation (const sm::vec<float, N>& v0)
        {
            this->scenematrix.set_identity();
            this->scenematrix.translate (v0);
            if constexpr (N == 4) {
                this->setSceneTranslationTexts (v0.less_one_dim());
            } else {
                this->setSceneTranslationTexts (v0);
            }
        }

        //! Set a translation (only) into the scene view matrix
        template <std::size_t N = 3> requires (N == 3) || (N == 4)
        void addSceneTranslation (const sm::vec<float, N>& v0) { this->scenematrix.pretranslate (v0); }

        //! Set a rotation (only) into the scene view matrix
        void setSceneRotation (const sm::quaternion<float>& r)
        {
            this->scenematrix.set_identity();
            this->scenematrix.rotate (r);
        }

        //! Add a rotation to the scene view matrix
        void addSceneRotation (const sm::quaternion<float>& r) { this->scenematrix.rotate (r); }

        //! Set a translation to the model view matrix
        template <std::size_t N = 3> requires (N == 3) || (N == 4)
        void setViewTranslation (const sm::vec<float, N>& v0)
        {
            this->viewmatrix.set_identity();
            this->viewmatrix.translate (v0);
        }

        //! Add a translation to the model view matrix
        template <std::size_t N = 3> requires (N == 3) || (N == 4)
        void addViewTranslation (const sm::vec<float, N>& v0) { this->viewmatrix.pretranslate (v0); }

        //! Set a rotation (only) into the view, but keep texts fixed
        void setViewRotationFixTexts (const sm::quaternion<float>& r)
        {
            sm::vec<> os = this->viewmatrix.translation();
            this->viewmatrix.set_identity();
            this->viewmatrix.translate (os);
            this->viewmatrix.rotate (r);
        }

        //! Set a rotation (only) into the view
        void setViewRotation (const sm::quaternion<float>& r)
        {
            sm::vec<> os = this->viewmatrix.translation();
            this->viewmatrix.set_identity();
            this->viewmatrix.translate (os);
            this->viewmatrix.rotate (r);
            this->setViewRotationTexts (r);
        }

        //! Apply a further rotation to the model view matrix
        void addViewRotation (const sm::quaternion<float>& r)
        {
            this->viewmatrix.rotate (r);
            this->addViewRotationTexts (r);
        }

        //! Apply a further rotation to the model view matrix, but keep texts fixed
        void addViewRotationFixTexts (const sm::quaternion<float>& r)
        {
            this->viewmatrix.rotate (r);
        }

        // The alpha attribute accessors
        void setAlpha (const float _a) { this->alpha = _a; }
        float getAlpha() const { return this->alpha; }
        void incAlpha()
        {
            this->alpha += 0.1f;
            this->alpha = this->alpha > 1.0f ? 1.0f : this->alpha;
        }
        void decAlpha()
        {
            this->alpha -= 0.1f;
            this->alpha = this->alpha < 0.0f ? 0.0f : this->alpha;
        }

        void setGamma (const float _g) { this->gamma = _g; }
        float getGamma () const { return this->gamma; }

        // The hide attribute accessors
        void setHide (const bool _h = true) { this->flags.set (vm_bools::hide, _h); }
        void toggleHide() { this->flags.flip (vm_bools::hide); }
        bool hidden() const { return this->flags.test (vm_bools::hide); }

        /*
         * Methods used by Visual::savegltf()
         */

        //! Get model translation in a json-friendly string
        std::string translation_str() { return this->viewmatrix.translation().str_mat(); }
        //! A getter for the viewmatrix translation of the origin (would be same as viewmatrix.translation)
        sm::vec<float> get_viewmatrix_origin() const
        {
            return (this->viewmatrix * sm::vec<float, 3>{0,0,0}).less_one_dim();
        }

        //! The centre of mass of the bounding box may not be the VisualModel's origin
        sm::vec<float> get_viewmatrix_bb_centre() const
        {
            return (this->viewmatrix * this->bb.mid()).less_one_dim();
        }

        //! Apply the viewmatrix to the model's bounding box and return it. You probably don't want
        //! this, instead, get_viewmatrix_obb gets the oriented bounding box, and with that you can
        //! collision detect with the separarating axis theorem.
        sm::interval<sm::vec<float>> get_viewmatrix_modelbb() const
        {
            sm::interval<sm::vec<float>> vmbb;
            vmbb.min = (this->viewmatrix * this->bb.min).less_one_dim();
            vmbb.max = (this->viewmatrix * this->bb.max).less_one_dim();
            return vmbb;
        }

        /*!
         * Returns a 3x4 matrix whose columns are the vectors obb_centre, obb_x, obb_y and obb_z
         * (the half-extent vectors) for the axis aligned bounding box *after* it has been
         * transformed (oriented) with the passed in @_viewmatrix.
         *
         * The returned mat can be passed to Visual::collision_detect(obb1, obb2)
         */
        sm::mat<float, 3, 4> get_viewmatrix_obb (const sm::mat<float, 4>& _viewmatrix) const
        {
            const sm::vec<float> bb_centre = this->bb.mid();
            const sm::vec<float> obb_x_end = (_viewmatrix * (bb_centre + this->bb_x)).less_one_dim();
            const sm::vec<float> obb_y_end = (_viewmatrix * (bb_centre + this->bb_y)).less_one_dim();
            const sm::vec<float> obb_z_end = (_viewmatrix * (bb_centre + this->bb_z)).less_one_dim();
            const sm::vec<float> obb_centre = (_viewmatrix * bb_centre).less_one_dim();
            sm::mat<float, 3, 4> obb;
            obb.set_col (0, obb_centre);
            obb.set_col (1, obb_x_end - obb_centre);
            obb.set_col (2, obb_y_end - obb_centre);
            obb.set_col (3, obb_z_end - obb_centre);
            return obb;
        }

        /*!
         * Returns a 3x4 matrix whose columns are the vectors obb_centre, obb_x, obb_y and obb_z for
         * the axis aligned bounding box *after* it has been oriented with this model's viewmatrix.
         */
        sm::mat<float, 3, 4> get_viewmatrix_obb() const { return this->get_viewmatrix_obb (this->viewmatrix); }

        /*!
         * Find collision between this model's oriented bounding box and another oriented bounding box.
         */
        bool collision_detect (const sm::mat<float, 3, 4>& obb2)
        {
            const sm::mat<float, 3, 4> obb1 = this->get_viewmatrix_obb (this->viewmatrix);
            return sm::geometry::obb_collision_detect<float>(obb1, obb2);
        }

        /*!
         * Find collision between this model's oriented bounding box and another model.
         */
        bool collision_detect (const VisualModel<glver>* mdl2)
        {
            const sm::mat<float, 3, 4> obb1 = this->get_viewmatrix_obb (this->viewmatrix);
            const sm::mat<float, 3, 4> obb2 = mdl2->get_viewmatrix_obb();
            return sm::geometry::obb_collision_detect<float>(obb1, obb2);
        }

        //! Return the number of elements in this->indices
        std::size_t indices_size() { return this->indices.size(); }
        float indices_max() { return this->idx_max; }
        float indices_min() { return this->idx_min; }
        std::size_t indices_bytes() { return this->indices.size() * sizeof (std::uint32_t); }
        //! Return base64 encoded version of indices
        std::string indices_base64()
        {
            std::vector<std::uint8_t> idx_bytes (this->indices.size() << 2, 0);
            std::size_t b = 0u;
            for (auto i : this->indices) {
                idx_bytes[b++] = i & 0xff;
                idx_bytes[b++] = i >> 8 & 0xff;
                idx_bytes[b++] = i >> 16 & 0xff;
                idx_bytes[b++] = i >> 24 & 0xff;
            }
            return sm::base64::encode (idx_bytes);
        }

        /*!
         * Find the extents of this VisualModel, returning it as the x range, the y range and the z range.
         */
        sm::vec<sm::interval<float>, 3> extents()
        {
            sm::vec<sm::interval<float>, 3> axis_extents;
            for (std::uint32_t i = 0; i < 3; ++i) { axis_extents[i].search_init(); }
            for (std::uint32_t j = 0; j < static_cast<std::uint32_t>(this->vertexPositions.size() - 2); j += 3) {
                for (std::uint32_t i = 0; i < 3; ++i) { axis_extents[i].update (this->vertexPositions[j+i]); }
            }
            return axis_extents;
        }

        /*!
         * Compute the max and min values of indices and vertexPositions/Colors/Normals for use
         * when saving gltf files
         */
        void computeVertexMaxMins()
        {
            // Compute index maxmins
            for (std::size_t i = 0u; i < this->indices.size(); ++i) {
                idx_max = this->indices[i] > idx_max ? this->indices[i] : idx_max;
                idx_min = this->indices[i] < idx_min ? this->indices[i] : idx_min;
            }
            // Check every 0th entry in vertex Positions, every 1st, etc for max in the

            if ((this->vertexPositions.size() / 3u) != (this->vertexColors.size() / this->ncol)
                || this->vertexPositions.size() != this->vertexNormals.size()) {
                throw std::runtime_error ("Expect vertexPositions, Colors and Normals vectors all to have same size");
            }

            for (std::size_t i = 0u; i < this->vertexPositions.size(); i += 3u) {
                vpos_maxes[0] =  (vertexPositions[i] > vpos_maxes[0]) ? vertexPositions[i] : vpos_maxes[0];
                vpos_maxes[1] =  (vertexPositions[i+1] > vpos_maxes[1]) ? vertexPositions[i+1] : vpos_maxes[1];
                vpos_maxes[2] =  (vertexPositions[i+2] > vpos_maxes[2]) ? vertexPositions[i+2] : vpos_maxes[2];
                vnorm_maxes[0] =  (vertexNormals[i] > vnorm_maxes[0]) ? vertexNormals[i] : vnorm_maxes[0];
                vnorm_maxes[1] =  (vertexNormals[i+1] > vnorm_maxes[1]) ? vertexNormals[i+1] : vnorm_maxes[1];
                vnorm_maxes[2] =  (vertexNormals[i+2] > vnorm_maxes[2]) ? vertexNormals[i+2] : vnorm_maxes[2];

                vpos_mins[0] =  (vertexPositions[i] < vpos_mins[0]) ? vertexPositions[i] : vpos_mins[0];
                vpos_mins[1] =  (vertexPositions[i+1] < vpos_mins[1]) ? vertexPositions[i+1] : vpos_mins[1];
                vpos_mins[2] =  (vertexPositions[i+2] < vpos_mins[2]) ? vertexPositions[i+2] : vpos_mins[2];
                vnorm_mins[0] =  (vertexNormals[i] < vnorm_mins[0]) ? vertexNormals[i] : vnorm_mins[0];
                vnorm_mins[1] =  (vertexNormals[i+1] < vnorm_mins[1]) ? vertexNormals[i+1] : vnorm_mins[1];
                vnorm_mins[2] =  (vertexNormals[i+2] < vnorm_mins[2]) ? vertexNormals[i+2] : vnorm_mins[2];
            }
            for (std::size_t i = 0u; i < this->vertexPositions.size(); i += this->ncol) {
                vcol_maxes[0] =  (vertexColors[i] > vcol_maxes[0]) ? vertexColors[i] : vcol_maxes[0];
                vcol_maxes[1] =  (vertexColors[i+1] > vcol_maxes[1]) ? vertexColors[i+1] : vcol_maxes[1];
                vcol_maxes[2] =  (vertexColors[i+2] > vcol_maxes[2]) ? vertexColors[i+2] : vcol_maxes[2];
                vcol_mins[0] =  (vertexColors[i] < vcol_mins[0]) ? vertexColors[i] : vcol_mins[0];
                vcol_mins[1] =  (vertexColors[i+1] < vcol_mins[1]) ? vertexColors[i+1] : vcol_mins[1];
                vcol_mins[2] =  (vertexColors[i+2] < vcol_mins[2]) ? vertexColors[i+2] : vcol_mins[2];
            }
        }

        std::size_t vpos_size() { return this->vertexPositions.size(); }
        std::string vpos_max() { return this->vpos_maxes.str_mat(); }
        std::string vpos_min() { return this->vpos_mins.str_mat(); }
        std::size_t vpos_bytes() { return this->vertexPositions.size() * sizeof (float); }
        std::string vpos_base64()
        {
            std::vector<std::uint8_t> _bytes (this->vertexPositions.size() << 2, 0);
            std::size_t b = 0u;
            float_bytes fb;
            for (auto i : this->vertexPositions) {
                fb.f = i;
                _bytes[b++] = fb.bytes[0];
                _bytes[b++] = fb.bytes[1];
                _bytes[b++] = fb.bytes[2];
                _bytes[b++] = fb.bytes[3];
            }
            return sm::base64::encode (_bytes);
        }
        std::size_t next_vpos_idx = 0;
        void init_vpos_accessor() { this->next_vpos_idx = 0; }
        sm::vec<float, 3> get_next_vpos()
        {
            sm::vec<float, 3> pos;
            pos.set_from (std::numeric_limits<float>::max());
            if (this->next_vpos_idx < this->vertexPositions.size()) {
                sm::vec<float, 4> tmp = {
                    this->vertexPositions[this->next_vpos_idx],
                    this->vertexPositions[this->next_vpos_idx + 1],
                    this->vertexPositions[this->next_vpos_idx + 2]
                };

                pos = (this->viewmatrix * tmp).less_one_dim();
                this->next_vpos_idx += 3;
            }
            return pos;
        }

        std::size_t vcol_size() { return this->vertexColors.size(); }
        std::string vcol_max() { return this->vcol_maxes.str_mat(); }
        std::string vcol_min() { return this->vcol_mins.str_mat(); }
        std::size_t vcol_bytes() { return this->vertexColors.size() * sizeof (float); }
        std::string vcol_base64()
        {
            std::vector<std::uint8_t> _bytes (this->vertexColors.size() << 2, 0);
            std::size_t b = 0u;
            float_bytes fb;
            for (auto i : this->vertexColors) {
                fb.f = i;
                _bytes[b++] = fb.bytes[0];
                _bytes[b++] = fb.bytes[1];
                _bytes[b++] = fb.bytes[2];
                _bytes[b++] = fb.bytes[3];
            }
            return sm::base64::encode (_bytes);
        }
        std::size_t vnorm_size() { return this->vertexNormals.size(); }
        std::string vnorm_max() { return this->vnorm_maxes.str_mat(); }
        std::string vnorm_min() { return this->vnorm_mins.str_mat(); }
        std::size_t vnorm_bytes() { return this->vertexNormals.size() * sizeof (float); }
        std::string vnorm_base64()
        {
            std::vector<std::uint8_t> _bytes (this->vertexNormals.size()<<2, 0);
            std::size_t b = 0u;
            float_bytes fb;
            for (auto i : this->vertexNormals) {
                fb.f = i;
                _bytes[b++] = fb.bytes[0];
                _bytes[b++] = fb.bytes[1];
                _bytes[b++] = fb.bytes[2];
                _bytes[b++] = fb.bytes[3];
            }
            return sm::base64::encode (_bytes);
        }
        std::size_t next_vnorm_idx = 0;
        void init_vnorm_accessor() { this->next_vnorm_idx = 0; }
        sm::vec<float, 3> get_next_vnorm()
        {
            sm::vec<float, 3> pos;
            pos.set_from (std::numeric_limits<float>::max());
            if (this->next_vnorm_idx < this->vertexPositions.size()) {
                pos = { this->vertexPositions[this->next_vnorm_idx],
                    this->vertexPositions[this->next_vnorm_idx + 1],
                    this->vertexPositions[this->next_vnorm_idx + 2] };
                this->next_vnorm_idx += 3;
            }
            return pos;
        }
        // end Visual::savegltf() methods

        // A VisualModel may be given a name
        std::string name = {};

        //! The current indices index
        std::uint32_t idx = 0u;
        std::uint32_t idx_bb = 0u;

        /*!
         * This is the upper limit for instance_count. We reserve max_isntances of space in the SSBO.
         *
         * Max number of instances in a model. Each *model* has to reserve space in the SSBOs which
         * are managed by VisualResources. VisualResources<glver>::max_instances must be larger than this.
         */
        std::uint32_t max_instances = 16 * 1024;
        //! The offset into the SSBOs for the instance data for this VisualModel
        std::uint32_t instance_start = 0;
        //! If drawing with instancing, how many instances? <= this->max_instances
        std::uint32_t instance_count = 0;
        //! If drawing with instancing, how many params will be used (these will be cycled through
        //! per-instance and there may be fewer than instance_count parameters)
        std::uint32_t instparam_count = 0;

        //! Set the scaling matrix for all instances
        void set_instance_scale (const float scl)
        {
            this->instscale.set_identity();
            this->instscale.scale (scl);
        }

        //! Set up the instance positions (with default params for colour, rotn, scale)
        void set_instance_data (const sm::vvec<sm::vec<float, 3>>& position)
        {
            sm::vvec<std::array<float, 3>> c = { this->instcolour };
            sm::vvec<float> a = { 1.0f };
            sm::vvec<float> s = { 1.0f };
            this->set_instance_data (position, c, a, s);
        }

        //! Set instance positions, with an array containing colour, alpha and scale values to apply
        //! to the instances. The size of colour, alpha and scale must match, but it may be of a
        //! different size to position.
        void set_instance_data (const sm::vvec<sm::vec<float, 3>>& position, const std::array<float, 3>& colour,
                                const float alpha = 1.0f, const float scale = 1.0f)
        {
            sm::vvec<std::array<float, 3>> c = { colour };
            sm::vvec<float> a = { alpha };
            sm::vvec<float> s = { scale };
            this->set_instance_data (position, c, a, s);
        }

        //! Set up the instance positions and params (colour, alpha, scale). Add rotation later on.
        void set_instance_data (const sm::vvec<sm::vec<float, 3>>& position,
                                const sm::vvec<std::array<float, 3>>& colour,
                                const sm::vvec<float>& alpha, const sm::vvec<float>& scale)
        {
            if (position.size() < 1) {
                // Clear data
                this->instance_count = 0;
                this->instparam_count = 0;
                mplot::VisualResources<glver>::i().instanced_needs_update (this->parentVis);
                return;
            }
            if (position.size() > this->max_instances) {
                std::string ee1 = "set_instance_data: Haven't reserved enough space for that. position.size() = ";
                std::string ee2 = std::to_string (position.size());
                std::string ee3 = " > max_instances = ";
                std::string ee4 = std::to_string (max_instances);
                throw std::runtime_error (ee1 + ee2 + ee3 + ee4);
            }
            if (colour.size() != scale.size() || colour.size() != alpha.size()) {
                throw std::runtime_error ("set_instance_data: params vvecs should all have same size (colour, rotn, scale)");
            }

            for (std::size_t i = 0; i < position.size(); ++i) {
                // Get access to the SSBO in VisualResources and add the 3 floats in position[i] at
                // the location defined by this->instance_start + i
                mplot::VisualResources<glver>::i().insert_instance_data (this->instance_start + i, position[i]);
            }
            this->instance_count = position.size();

            for (std::size_t i = 0; i < colour.size(); ++i) {
                mplot::VisualResources<glver>::i().insert_instparam_data (this->instance_start + i, colour[i], alpha[i], scale[i]);
            }
            this->instparam_count = colour.size();

            mplot::VisualResources<glver>::i().instanced_needs_update (this->parentVis);
        }

        //! Setter for the parent ID, parentVis
        void set_parent (const std::uint32_t _vis)
        {
            if (this->parentVis == std::numeric_limits<std::uint32_t>::max()) { this->parentVis = _vis; }
        }

        // Flags defaults.
        constexpr sm::flags<vm_bools> flags_defaults()
        {
            sm::flags<vm_bools> _flags;
            _flags.set (vm_bools::postVertexInitRequired, false);
            _flags.set (vm_bools::twodimensional, false);
            _flags.set (vm_bools::hide, false);
            _flags.set (vm_bools::wireframe, false);
            _flags.set (vm_bools::greyscale, false);
            _flags.set (vm_bools::show_bb, false);
            _flags.set (vm_bools::compute_bb, true);
            return _flags;
        }

        // State/options flags
        sm::flags<vm_bools> flags = flags_defaults();

        // Setters for flags
        void show_bb (const bool val) { this->flags.set (vm_bools::show_bb, val); }
        void compute_bb (const bool val) { this->flags.set (vm_bools::compute_bb, val); }

        /*!
         * An interval can be used for an axis-aligned bounding box for this VisualModel. You can
         * get the centre with bb.mid().
         */
        sm::interval<sm::vec<float>> bb;
        std::array<float, 3> colour_bb = mplot::colour::grey90;
        // Bounding box half-extent vectors (which can be converted into an oriented bb with the viewmatrix)
        sm::vec<float> bb_x = {};
        sm::vec<float> bb_y = {};
        sm::vec<float> bb_z = {};

        void twodimensional (const bool val) { this->flags.set (vm_bools::twodimensional, val); }
        bool twodimensional() const { return this->flags.test (vm_bools::twodimensional); }

        // Wireframe rendering is not aviailable on GL ES
        template<bool gles=false> requires (mplot::gl::version::gles (glver) == false)
        void wireframe (const bool val) { this->flags.set (vm_bools::wireframe, val); }
        template<bool gles=false> requires (mplot::gl::version::gles (glver) == false)
        bool wireframe() const { return this->flags.test (vm_bools::wireframe); }

        void greyscale (const bool val) { this->flags.set (vm_bools::greyscale, val); }
        bool greyscale() const { return this->flags.test (vm_bools::greyscale); }

        void instanced (const bool val) { this->flags.set (vm_bools::instanced, val); }
        bool instanced() const { return this->flags.test (vm_bools::instanced); }

        //! Getter for vertex positions (for mplot::NormalsVisual)
        std::vector<float> getVertexPositions() { return this->vertexPositions; }
        //! Getter for vertex normals (for mplot::NormalsVisual)
        std::vector<float> getVertexNormals() { return this->vertexNormals; }
        std::vector<float> getVertexColors() { return this->vertexColors; }

        // A vector of meshgroups to be appended to the end of this VisualModel. The vertices in
        // these meshgroups are added after the call to initializeVertices.
        std::vector<mplot::meshgroup> extra_meshgroups;

        // Add a meshgroup by pointer. These are appended at the end of initializeVertices
        void addMeshgroup (const mplot::meshgroup& mg) { this->extra_meshgroups.push_back (mg); }

    protected:

        //! The model-specific view matrix. Used to transform the pose of the model in the scene.
        sm::mat<float, 4> viewmatrix = sm::mat<float, 4>::identity();
        /*!
         * The scene view matrix. Each VisualModel has a copy of the scenematrix. It's set in
         * Visual::render. Different VisualModels may have different scenematrices (for example, the
         * CoordArrows has a different scenematrix from other VisualModels, and models marked
         * 'twodimensional' also have a different scenematrix).
         */
        sm::mat<float, 4> scenematrix = sm::mat<float, 4>::identity();

        /*!
         * Instance scaling. This matrix can be used to control the scale of all instances of an
         * instanced VisualModel
         */
        sm::mat<float, 4> instscale = sm::mat<float, 4>::identity();

        /*!
         * The colour for all instances. This is used if you don't set colour in your instance params.
         */
        std::array<float, 3> instcolour = mplot::colour::yellow;

        //! Contains the positions within the vbo array of the different vertex buffer objects
        enum VBOPos { posnVBO, normVBO, colVBO, idxVBO, numVBO };

        /*
         * Compute positions and colours of vertices for the hexes and store in these:
         */

        //! The OpenGL Vertex Array Object
        std::uint32_t vao = 0;

        //! Vertex Buffer Objects stored in an array
        std::unique_ptr<std::uint32_t[]> vbos;

        //! CPU-side data for indices
        std::vector<std::uint32_t> indices = {};
        //! CPU-side data for vertex positions
        std::vector<float> vertexPositions = {};
        //! CPU-side data for vertex normals
        std::vector<float> vertexNormals = {};
        //! CPU-side data for vertex colours
        std::vector<float> vertexColors = {};

        //! Number of elements in a colour (if 4, then last element is alpha)
        std::uint32_t ncol = 3;

        // OpenGL arrays for the bounding box, if needed
        std::uint32_t vao_bb = 0;
        std::unique_ptr<std::uint32_t[]> vbos_bb;
        std::vector<std::uint32_t> indices_bb = {};
        std::vector<float> vpos_bb = {};
        std::vector<float> vnorm_bb = {};
        std::vector<float> vcol_bb = {};

        static constexpr float _max = std::numeric_limits<float>::max();
        static constexpr float _low = std::numeric_limits<float>::lowest();

        // The max and min values in the next 8 attributes are only computed if gltf files are going
        // to be output by Visual::savegltf()

        //! Max values of 0th, 1st and 2nd coordinates in vertexPositions
        sm::vec<float, 3> vpos_maxes = { _low, _low, _low }; // fixme: same as bounding box!
        //! Min values in vertexPositions
        sm::vec<float, 3> vpos_mins = { _max, _max, _max };
        sm::vec<float, 3> vcol_maxes = { _low, _low, _low };
        sm::vec<float, 3> vcol_mins = { _max, _max, _max };
        sm::vec<float, 3> vnorm_maxes = { _low, _low, _low };
        sm::vec<float, 3> vnorm_mins = { _max, _max, _max };
        //! Max value in indices
        std::uint32_t idx_max = 0u;
        //! Min value in indices.
        std::uint32_t idx_min = std::numeric_limits<std::uint32_t>::max();

        //! A model-wide alpha value for the shader
        float alpha = 1.0f;

        //! A per-model gamma value to interpret the colours in the model. Applied in the vertex shader.
        float gamma = 1.0f;

        // The mplot::VisualBase in which this model exists.
        std::uint32_t parentVis = std::numeric_limits<std::uint32_t>::max();

        //! A vector of pointers to text models that should be rendered.
        std::vector<std::unique_ptr<mplot::VisualTextModel<glver>>> texts;

        //! Set up a vertex buffer object - bind, buffer and set vertex array object
        //! attribute. n_dims = 3 for position, normal, 3 or 4 for colour.
        void setupVBO (std::uint32_t& buf, std::vector<float>& dat, std::uint32_t bufferAttribPosition, std::uint32_t n_dims)
        {
            std::size_t sz = dat.size() * sizeof(float);

            if (this->parentVis == std::numeric_limits<std::uint32_t>::max()) {
                throw std::runtime_error ("parentVis is unset");
            }
            GladGLContext* glfn = mplot::VisualResources<glver>::i().get_glfn (this->parentVis);
            glfn->BindBuffer (GL_ARRAY_BUFFER, buf);
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
            glfn->BufferData (GL_ARRAY_BUFFER, sz, dat.data(), GL_STATIC_DRAW);
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
            glfn->VertexAttribPointer (bufferAttribPosition, n_dims, GL_FLOAT, GL_FALSE, 0, (void*)(0));
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
            glfn->EnableVertexAttribArray (bufferAttribPosition);
            mplot::gl::Util::checkError (__FILE__, __LINE__, glfn);
        }

        //! Push three floats onto the vector of floats \a vp
        void vertex_push (const float& x, const float& y, const float& z, std::vector<float>& vp)
        {
            vp.emplace_back (x);
            vp.emplace_back (y);
            vp.emplace_back (z);
        }
        //! Push four floats onto the vector of floats \a vp
        void vertex_push (const float& x, const float& y, const float& z, const float& w, std::vector<float>& vp)
        {
            vp.emplace_back (x);
            vp.emplace_back (y);
            vp.emplace_back (z);
            vp.emplace_back (w);
        }
        //! Push array of 3 floats onto the vector of floats \a vp N is the number of dimensions in
        //! the passed in normal or position arr, but only 3 are ever stored.
        template<std::size_t N = 3> requires (N == 3 || N == 4)
        void vertex_push (const std::array<float, N>& arr, std::vector<float>& vp)
        {
            vp.emplace_back (arr[0]);
            vp.emplace_back (arr[1]);
            vp.emplace_back (arr[2]);
            // Ignore any fourth element
        }
        //! Push sm::vec of 3 floats onto the vector of floats \a vp
        template<std::size_t N = 3> requires (N == 3 || N == 4)
        void vertex_push (const sm::vec<float, N>& vec, std::vector<float>& vp)
        {
            vp.emplace_back (vec[0]);
            vp.emplace_back (vec[1]);
            vp.emplace_back (vec[2]);
            // Ignore any fourth element
        }
        template<std::size_t N = 3> requires (N == 3 || N == 4)
        void vertex_push_colour (const std::array<float, N>& arr, std::vector<float>& vp)
        {
            vp.emplace_back (arr[0]);
            vp.emplace_back (arr[1]);
            vp.emplace_back (arr[2]);
            // For colour, fourth element may be alpha
            if (this->ncol == 4) {
                if constexpr (N == 4) {
                    vp.emplace_back (arr[3]);
                } else {
                    vp.emplace_back (1.0f);
                }
            }
        }
        //! Push sm::vec of 3 floats onto the vector of floats \a vp
        template<std::size_t N = 3> requires (N == 3 || N == 4)
        void vertex_push_colour (const sm::vec<float, N>& vec, std::vector<float>& vp)
        {
            vp.emplace_back (vec[0]);
            vp.emplace_back (vec[1]);
            vp.emplace_back (vec[2]);
            if (this->ncol == 4) {
                if constexpr (N == 4) {
                    vp.emplace_back (vec[3]);
                } else {
                    vp.emplace_back (1.0f);
                }
            }
        }

        /*!
         * Add the given meshgroup to this VisualModel
         */
        void computeMeshgroup (const mplot::meshgroup& mg)
        {
            mg.validate();

            bool single_colr = mg.colours.empty();
            for (std::uint32_t i = 0; i < mg.positions.size(); ++i) {
                // We apply mg.transform *here*, rather than writing it into the viewmatrix. This is
                // because other elements of this visual model may be added with the assumption of an
                // identity viewmatrix.
                this->vertex_push (mg.transform * mg.positions[i], this->vertexPositions);
                this->vertex_push (mg.transform * mg.normals[i], this->vertexNormals);
                if (single_colr) {
                    this->vertex_push_colour (mg.single_colour, this->vertexColors);
                } else {
                    this->vertex_push_colour (mg.colours[i], this->vertexColors);
                }
            }
            for (std::uint32_t i = 0; i < mg.indices.size(); ++i) {
                this->indices.push_back (mg.indices[i] + this->idx);
            }
            this->idx += mg.positions.size();
        }

        /**
         * START vertex/index computation code
         *
         * ALL methods below this point are for computing vertices.
         *
         * The metheds compute vertexPositions/Normals/Colors along with indices in a form suitable
         * for use with GL's DrawElements (or DrawElementsInstanced) drawing call.
         */

        /*!
         * Create a tube from \a start to \a end, with radius \a r and a colour which
         * transitions from the colour \a colStart to \a colEnd.
         *
         * This version simply sub-calls into computeFlaredTube which will randomly choose the angle
         * of the vertices around the centre of each end cap.
         *
         * \param idx The index into the 'vertex array'
         * \param start The start of the tube
         * \param end The end of the tube
         * \param colStart The tube starting colour
         * \param colEnd The tube's ending colour
         * \param r Radius of the tube
         * \param segments Number of segments used to render the tube
         */
        void computeTube (sm::vec<float> start, sm::vec<float> end,
                          std::array<float, 3> colStart, std::array<float, 3> colEnd,
                          float r = 1.0f, std::int32_t segments = 12)
        {
            this->computeFlaredTube (start, end, colStart, colEnd, r, r, segments);
        }

        /*!
         * Compute a tube. This version requires unit vectors for orientation of the
         * tube end faces/vertices (useful for graph markers). The other version uses a
         * randomly chosen vector to do this.
         *
         * Create a tube from \a start to \a end, with radius \a r and a colour which
         * transitions from the colour \a colStart to \a colEnd.
         *
         * \param start The start of the tube
         * \param end The end of the tube
         * \param _ux a vector in the x axis direction for the end face
         * \param _uy a vector in the y axis direction. _ux ^ _uy gives the end cap normal
         * \param colStart The tube starting colour
         * \param colEnd The tube's ending colour
         * \param r Radius of the tube
         * \param segments Number of segments used to render the tube
         * \param rotation A rotation in the _ux/_uy plane to orient the vertices of the
         * tube. Useful if this is to be a short tube used as a graph marker.
         * \param bb If true, write into the bounding box arrays, not the main ones
         */
        void computeTube (sm::vec<float> start, sm::vec<float> end,
                          sm::vec<float> _ux, sm::vec<float> _uy,
                          std::array<float, 3> colStart, std::array<float, 3> colEnd,
                          float r = 1.0f, std::int32_t segments = 12, float rotation = 0.0f, bool bb = false)
        {
            // The vector from start to end defines direction of the tube
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;

            // v is a face normal
            sm::vec<float> v = _ux.cross(_uy);
            v.renormalize();

            // If bounding box, populate different buffers:
            std::vector<float>& vp = bb ? this->vpos_bb : this->vertexPositions;
            std::vector<float>& vn = bb ? this->vnorm_bb : this->vertexNormals;
            std::vector<float>& vc = bb ? this->vcol_bb : this->vertexColors;
            std::vector<std::uint32_t>& idcs = bb ? this->indices_bb : this->indices;
            std::uint32_t& _idx = bb ? this->idx_bb : this->idx;

            // Push the central point of the start cap - this is at location vstart
            this->vertex_push (vstart, vp);
            this->vertex_push (-v, vn);
            this->vertex_push_colour (colStart, vc);

            // Start cap vertices (a triangle fan)
            for (std::int32_t j = 0; j < segments; j++) {
                // t is the angle of the segment
                float t = rotation + j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = _ux * std::sin(t) * r + _uy * std::cos(t) * r;
                this->vertex_push (vstart+c, vp);
                this->vertex_push (-v, vn);
                this->vertex_push_colour (colStart, vc);
            }

            // Intermediate, near start cap. Normals point in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = rotation + j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = _ux * std::sin(t) * r + _uy * std::cos(t) * r;
                this->vertex_push (vstart+c, vp);
                c.renormalize();
                this->vertex_push (c, vn);
                this->vertex_push_colour (colStart, vc);
            }

            // Intermediate, near end cap. Normals point in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = rotation + (float)j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = _ux * std::sin(t) * r + _uy * std::cos(t) * r;
                this->vertex_push (vend+c, vp);
                c.renormalize();
                this->vertex_push (c, vn);
                this->vertex_push_colour (colEnd, vc);
            }

            // Bottom cap vertices
            for (std::int32_t j = 0; j < segments; j++) {
                float t = rotation + (float)j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = _ux * std::sin(t) * r + _uy * std::cos(t) * r;
                this->vertex_push (vend+c, vp);
                this->vertex_push (v, vn);
                this->vertex_push_colour (colEnd, vc);
            }

            // Bottom cap. Push centre vertex as the last vertex.
            this->vertex_push (vend, vp);
            this->vertex_push (v, vn);
            this->vertex_push_colour (colEnd, vc);

            // Number of vertices = segments * 4 + 2.
            std::int32_t nverts = (segments * 4) + 2;

            // After creating vertices, push all the indices.
            std::uint32_t capMiddle = _idx;
            std::uint32_t capStartIdx = _idx + 1u;
            std::uint32_t endMiddle = _idx + static_cast<std::uint32_t>(nverts) - 1u;
            std::uint32_t endStartIdx = capStartIdx + (3u * segments);

            // Start cap indices
            for (std::int32_t j = 0; j < segments-1; j++) {
                idcs.push_back (capMiddle);
                idcs.push_back (capStartIdx + j);
                idcs.push_back (capStartIdx + 1 + j);
            }
            // Last one
            idcs.push_back (capMiddle);
            idcs.push_back (capStartIdx + segments - 1);
            idcs.push_back (capStartIdx);

            // Middle sections
            for (std::int32_t lsection = 0; lsection < 3; ++lsection) {
                capStartIdx = _idx + 1 + lsection*segments;
                endStartIdx = capStartIdx + segments;
                for (std::int32_t j = 0; j < segments; j++) {
                    idcs.push_back (capStartIdx + j);
                    if (j == (segments-1)) {
                        idcs.push_back (capStartIdx);
                    } else {
                        idcs.push_back (capStartIdx + 1 + j);
                    }
                    idcs.push_back (endStartIdx + j);
                    idcs.push_back (endStartIdx + j);
                    if (j == (segments-1)) {
                        idcs.push_back (endStartIdx);
                    } else {
                        idcs.push_back (endStartIdx + 1 + j);
                    }
                    if (j == (segments-1)) {
                        idcs.push_back (capStartIdx);
                    } else {
                        idcs.push_back (capStartIdx + j + 1);
                    }
                }
            }

            // bottom cap
            for (std::int32_t j = 0; j < segments-1; j++) {
                idcs.push_back (endMiddle);
                idcs.push_back (endStartIdx + j);
                idcs.push_back (endStartIdx + 1 + j);
            }
            idcs.push_back (endMiddle);
            idcs.push_back (endStartIdx + segments - 1);
            idcs.push_back (endStartIdx);

            // Update idx
            _idx += nverts;
        } // end computeTube with ux/uy vectors for faces

        /*!
         * A 'draw an arrow' primitive. This is a 3D, tubular arrow made of a tube and a cone.
         *
         * \param start Start coordinate of the arrow
         *
         * \param end End coordinate of the arrow
         *
         * \param clr The colour for the arrow
         *
         * \param tube_radius Radius of arrow shaft. If < 0, then set from (end-start).length()
         *
         * \param arrowhead_prop The proportion of the arrow length that the head should take up
         *
         * \param cone_radius Radisu of cone that make the arrow head. If < 0, then set from
         * tube_radius
         *
         * \param shapesides How many facets to draw tube/cone with
         */
        void computeArrow (const sm::vec<float>& start, const sm::vec<float>& end,
                           const std::array<float, 3> clr,
                           float tube_radius = -1.0f,
                           float arrowhead_prop = -1.0f,
                           float cone_radius = -1.0f,
                           const std::int32_t shapesides = 18)
        {
            // The right way to draw an arrow.
            sm::vec<float> arrow_line = end - start;
            float len = arrow_line.length();
            // Unless client code specifies, compute tube radius from length of arrow
            if (tube_radius < 0.0f) { tube_radius = len / 40.0f; }
            if (arrowhead_prop < 0.0f) { arrowhead_prop = 0.15f; }
            if (cone_radius < 0.0f) { cone_radius = 1.75f * tube_radius; }
            // We don't draw the full tube
            sm::vec<float> cone_start = arrow_line.shorten (len * arrowhead_prop);
            cone_start += start;
            this->computeTube (start, cone_start, clr, clr, tube_radius, shapesides);
            float conelen = (end-cone_start).length();
            if (arrow_line.length() > conelen) {
                this->computeCone (cone_start, end, 0.0f, clr, cone_radius, shapesides);
            }
        }

        /*!
         * Create a flared tube from \a start to \a end, with radius \a r at the start and a colour
         * which transitions from the colour \a colStart to \a colEnd. The radius of the end is
         * determined by the given angle, flare, in radians.
         *
         * \param idx The index into the 'vertex array'
         * \param start The start of the tube
         * \param end The end of the tube
         * \param colStart The tube starting colour
         * \param colEnd The tube's ending colour
         * \param r Radius of the tube
         * \param segments Number of segments used to render the tube
         * \param flare The angle, measured wrt the direction of the tube in radians, by which the
         * tube 'flares'
         */
        void computeFlaredTube (sm::vec<float> start, sm::vec<float> end,
                                std::array<float, 3> colStart, std::array<float, 3> colEnd,
                                float r = 1.0f, std::int32_t segments = 12, float flare = 0.0f)
        {
            // Find the length of the tube
            sm::vec<float> v = end - start;
            float l = v.length();
            // Compute end radius from the length and the flare angle:
            float r_add = l * std::tan (std::abs(flare)) * (flare > 0.0f ? 1.0f : -1.0f);
            float r_end = r + r_add;
            // Now call into the other overload:
            this->computeFlaredTube (start, end, colStart, colEnd, r, r_end, segments);
        }

        /*!
         * Create a flared tube from \a start to \a end, with radius \a r at the start and a colour
         * which transitions from the colour \a colStart to \a colEnd. The radius of the end is
         * r_end, given as a function argument.
         *
         * \param start The start of the tube
         * \param end The end of the tube
         * \param colStart The tube starting colour
         * \param colEnd The tube's ending colour
         * \param r Radius of the tube's start cap
         * \param r_end radius of the end cap
         * \param segments Number of segments used to render the tube
         */
        void computeFlaredTube (sm::vec<float> start, sm::vec<float> end,
                                std::array<float, 3> colStart, std::array<float, 3> colEnd,
                                float r = 1.0f, float r_end = 1.0f, std::int32_t segments = 12)
        {
            // The vector from start to end defines a vector and a plane. Find a
            // 'circle' of points in that plane.
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;
            sm::vec<float> v = vend - vstart;
            v.renormalize();

            // circle in a plane defined by a point (v0 = vstart or vend) and a normal
            // (v) can be found: Choose random vector vr. A vector inplane = vr ^ v. The
            // unit in-plane vector is inplane.normalise. Can now use that vector in the
            // plan to define a point on the circle. Note that this starting point on
            // the circle is at a random position, which means that this version of
            // computeTube is useful for tubes that have quite a few segments.
            sm::vec<float> rand_vec;
            rand_vec.randomize();
            sm::vec<float> inplane = rand_vec.cross(v);
            inplane.renormalize();

            // Now use parameterization of circle inplane = p1-x1 and
            // c1(t) = ( (p1-x1).normalized std::sin(t) + v.normalized cross (p1-x1).normalized * std::cos(t) )
            // c1(t) = ( inplane std::sin(t) + v * inplane * std::cos(t)
            sm::vec<float> v_x_inplane = v.cross(inplane);

            // Push the central point of the start cap - this is at location vstart
            this->vertex_push (vstart, this->vertexPositions);
            this->vertex_push (-v, this->vertexNormals);
            this->vertex_push_colour (colStart, this->vertexColors);

            // Start cap vertices. Draw as a triangle fan, but record indices so that we
            // only need a single call to glDrawElements.
            for (std::int32_t j = 0; j < segments; j++) {
                // t is the angle of the segment
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r;
                this->vertex_push (vstart+c, this->vertexPositions);
                this->vertex_push (-v, this->vertexNormals);
                this->vertex_push_colour (colStart, this->vertexColors);
            }

            // Intermediate, near start cap. Normals point in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r;
                this->vertex_push (vstart+c, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (colStart, this->vertexColors);
            }

            // Intermediate, near end cap. Normals point in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = (float)j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r_end + v_x_inplane * std::cos(t) * r_end;
                this->vertex_push (vend+c, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (colEnd, this->vertexColors);
            }

            // Bottom cap vertices
            for (std::int32_t j = 0; j < segments; j++) {
                float t = (float)j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r_end + v_x_inplane * std::cos(t) * r_end;
                this->vertex_push (vend+c, this->vertexPositions);
                this->vertex_push (v, this->vertexNormals);
                this->vertex_push_colour (colEnd, this->vertexColors);
            }

            // Bottom cap. Push centre vertex as the last vertex.
            this->vertex_push (vend, this->vertexPositions);
            this->vertex_push (v, this->vertexNormals);
            this->vertex_push_colour (colEnd, this->vertexColors);

            // Note: number of vertices = segments * 4 + 2.
            std::int32_t nverts = (segments * 4) + 2;

            // After creating vertices, push all the indices.
            std::uint32_t capMiddle = this->idx;
            std::uint32_t capStartIdx = this->idx + 1u;
            std::uint32_t endMiddle = this->idx + static_cast<std::uint32_t>(nverts) - 1u;
            std::uint32_t endStartIdx = capStartIdx + (3u * segments);

            // Start cap
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (capMiddle);
                this->indices.push_back (capStartIdx + j);
                this->indices.push_back (capStartIdx + 1 + j);
            }
            // Last one
            this->indices.push_back (capMiddle);
            this->indices.push_back (capStartIdx + segments - 1);
            this->indices.push_back (capStartIdx);

            // Middle sections
            for (std::int32_t lsection = 0; lsection < 3; ++lsection) {
                capStartIdx = this->idx + 1 + lsection*segments;
                endStartIdx = capStartIdx + segments;
                // This does sides between start and end. I want to do this three times.
                for (std::int32_t j = 0; j < segments; j++) {
                    // Triangle 1
                    this->indices.push_back (capStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + 1 + j);
                    }
                    this->indices.push_back (endStartIdx + j);
                    // Triangle 2
                    this->indices.push_back (endStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (endStartIdx);
                    } else {
                        this->indices.push_back (endStartIdx + 1 + j);
                    }
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + j + 1);
                    }
                }
            }

            // Bottom cap
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (endMiddle);
                this->indices.push_back (endStartIdx + j);
                this->indices.push_back (endStartIdx + 1 + j);
            }
            // Last one
            this->indices.push_back (endMiddle);
            this->indices.push_back (endStartIdx + segments - 1);
            this->indices.push_back (endStartIdx);

            // Update idx
            this->idx += nverts;
        } // end computeFlaredTube with randomly initialized end vertices

        /*!
         * Create an open (no end caps) flared tube from \a start to \a end, with radius
         * \a r at the start and a colour which transitions from the colour \a colStart
         * to \a colEnd. The radius of the end is r_end, given as a function argument.
         *
         * This has a normal vector for the start and end of the tube, so that the
         * circles can be angled.
         *
         * \param start The start of the tube
         * \param end The end of the tube
         * \param colStart The tube starting colour
         * \param colEnd The tube's ending colour
         * \param n_start The normal of the start 'face'
         * \param n_end The normal of the end 'face'
         *
         * \param z_start A vector pointing to the first vertex on the tube. allows
         * orientation of tube faces for connected tubes (which is what this primitive
         * is all about)
         *
         * \param r Radius of the tube's start circle
         * \param r_end radius of the end circle
         * \param segments Number of segments used to render the tube
         */
        void computeOpenFlaredTube (sm::vec<float> start, sm::vec<float> end,
                                    sm::vec<float> n_start, sm::vec<float> n_end,
                                    std::array<float, 3> colStart, std::array<float, 3> colEnd,
                                    float r = 1.0f, float r_end = 1.0f, std::int32_t segments = 12)
        {
            // The vector from start to end defines a vector and a plane. Find a
            // 'circle' of points in that plane.
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;
            sm::vec<float> v = vend - vstart;
            v.renormalize();

            // Two rotations about our face normals
            sm::quaternion<float> rotn_start (n_start, sm::mathconst<float>::pi_over_2);
            sm::quaternion<float> rotn_end (-n_end, sm::mathconst<float>::pi_over_2);

            sm::vec<float> inplane = v.cross (n_start);
            // The above is no good if n_start and v are colinear. In that case choose random inplane:
            if (inplane.length() < std::numeric_limits<float>::epsilon()) {
                sm::vec<float> rand_vec;
                rand_vec.randomize();
                inplane = rand_vec.cross(v);
            }
            inplane.renormalize();

            // inplane defines a plane, n_start defines a plane. Our first point is the
            // intersection of the two planes and the circle of the end.
            sm::vec<float> v_x_inplane = n_start.cross (inplane);// rotn_start * inplane;
            v_x_inplane.renormalize();

            // If r == r_end we want a circular cross section tube (and not an elliptical cross section).
            float r_mod = r / v_x_inplane.cross (v).length();

            // Start ring of vertices. Normals point in direction c
            // Now use parameterization of circle inplane = p1-x1 and
            // c1(t) = ( (p1-x1).normalized std::sin(t) + v.normalized cross (p1-x1).normalized * std::cos(t) )
            // c1(t) = ( inplane std::sin(t) + v * inplane * std::cos(t)
            for (std::int32_t j = 0; j < segments; j++) {
                float t = static_cast<float>(j) * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r_mod;
                this->vertex_push (vstart + c, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (colStart, this->vertexColors);
            }

            // end ring of vertices. Normals point in direction c
            v_x_inplane = inplane.cross (n_end);
            v_x_inplane.renormalize();
            r_mod = r_end / v_x_inplane.cross (v).length();

            for (std::int32_t j = 0; j < segments; j++) {
                float t = static_cast<float>(j) * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r_end + v_x_inplane * std::cos(t) * r_mod;
                this->vertex_push (vend + c, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (colEnd, this->vertexColors);
            }

            // Number of vertices
            std::int32_t nverts = (segments * 2);

            // After creating vertices, push all the indices.
            std::uint32_t sIdx = this->idx;
            std::uint32_t eIdx = sIdx + segments;
            // This does sides between start and end
            for (std::int32_t j = 0; j < segments; j++) {
                // Triangle 1
                this->indices.push_back (sIdx + j);
                if (j == (segments-1)) {
                    this->indices.push_back (sIdx);
                } else {
                    this->indices.push_back (sIdx + 1 + j);
                }
                this->indices.push_back (eIdx + j);
                // Triangle 2
                this->indices.push_back (eIdx + j);
                if (j == (segments-1)) {
                    this->indices.push_back (eIdx);
                } else {
                    this->indices.push_back (eIdx + 1 + j);
                }
                if (j == (segments-1)) {
                    this->indices.push_back (sIdx);
                } else {
                    this->indices.push_back (sIdx + j + 1);
                }
            }

            // Update idx
            this->idx += nverts;
        } // end computeOpenFlaredTube

        // An open, but un-flared tube with no end caps
        void computeOpenTube (sm::vec<float> start, sm::vec<float> end,
                              sm::vec<float> n_start, sm::vec<float> n_end,
                              std::array<float, 3> colStart, std::array<float, 3> colEnd,
                              float r = 1.0f, std::int32_t segments = 12)
        {
            this->computeOpenFlaredTube (start, end, n_start, n_end, colStart, colEnd, r, r, segments);
        }


        void computeFlatQuad (sm::vec<float, 4> c1, sm::vec<float, 4> c2,
                              sm::vec<float, 4> c3, sm::vec<float, 4> c4,
                              std::array<float, 3> col)
        {
            this->computeFlatQuad (c1.less_one_dim(), c2.less_one_dim(), c3.less_one_dim(), c4.less_one_dim(), col);
        }

        //! Compute a Quad from 4 arbitrary corners which must be ordered clockwise around the quad.
        void computeFlatQuad (sm::vec<float> c1, sm::vec<float> c2,
                              sm::vec<float> c3, sm::vec<float> c4,
                              std::array<float, 3> col)
        {
            // v is the face normal
            sm::vec<float> u1 = c1-c2;
            sm::vec<float> u2 = c2-c3;
            sm::vec<float> v = u2.cross(u1);
            v.renormalize();

            // Push corner vertices
            std::size_t vpsz = this->vertexPositions.size();
            this->vertexPositions.resize (vpsz + 12);
            for (std::uint32_t i = 0; i < 3u; ++i) { this->vertexPositions[vpsz++] = c1[i]; }
            for (std::uint32_t i = 0; i < 3u; ++i) { this->vertexPositions[vpsz++] = c2[i]; }
            for (std::uint32_t i = 0; i < 3u; ++i) { this->vertexPositions[vpsz++] = c3[i]; }
            for (std::uint32_t i = 0; i < 3u; ++i) { this->vertexPositions[vpsz++] = c4[i]; }

            // Colours/normals
            std::size_t vcsz = this->vertexColors.size();
            std::size_t vnsz = this->vertexNormals.size();
            this->vertexColors.resize (vcsz + 12);
            this->vertexNormals.resize (vnsz + 12);
            for (std::uint32_t i = 0; i < 4u; ++i) {
                for (std::uint32_t j = 0; j < 3u; ++j) {
                    this->vertexColors[vcsz++] = col[j];
                    this->vertexNormals[vnsz++] = v[j];
                }
                // Alpha 1 as incoming colour does not have alpha
                if (this->ncol == 4) { this->vertexColors[vcsz++] = 1.0f; }
            }

            std::size_t i0 = this->indices.size();
            this->indices.resize (i0 + 6, 0);
            this->indices[i0++] = this->idx;
            this->indices[i0++] = this->idx + 2;
            this->indices[i0++] = this->idx + 1;
            this->indices[i0++] = this->idx;
            this->indices[i0++] = this->idx + 3;
            this->indices[i0++] = this->idx + 2;

            this->idx += 4;
        }

        /*!
         * Compute a flat polygon.
         *
         * Create a flat polygon with segments outer edges. Radius \a r and colour \a col.
         *
         * \param vstart The centre of the polygon
         * \param _ux a vector in the x axis direction for the end face
         * \param _uy a vector in the y axis direction. If not same length as _ux, distortions will be seen
         * \param col The polygon colour
         * \param r Radius
         * \param segments Number of segments used to render the polygon
         * \param rotation A rotation in the ux/uy plane to orient the vertices of the polygon.
         */
        void computeFlatPoly (sm::vec<float> vstart,
                              sm::vec<float> _ux, sm::vec<float> _uy,
                              std::array<float, 3> col,
                              float r = 1.0f, std::int32_t segments = 12, float rotation = 0.0f)
        {
            // v is a face normal
            sm::vec<float> v = _uy.cross(_ux);
            v.renormalize();

            // Push the central point of the start cap - this is at location vstart
            this->vertex_push (vstart, this->vertexPositions);
            this->vertex_push (-v, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            // Polygon vertices (a triangle fan)
            for (std::int32_t j = 0; j < segments; j++) {
                // t is the angle of the segment
                float t = rotation + j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = _ux * std::sin(t) * r + _uy * std::cos(t) * r;
                this->vertex_push (vstart+c, this->vertexPositions);
                this->vertex_push (-v, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
            }

            // Number of vertices
            std::int32_t nverts = segments + 1;

            // After creating vertices, push all the indices.
            std::uint32_t capMiddle = this->idx;
            std::uint32_t capStartIdx = this->idx + 1;

            // Start cap indices
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (capMiddle);
                this->indices.push_back (capStartIdx + j);
                this->indices.push_back (capStartIdx + 1 + j);
            }
            // Last one
            this->indices.push_back (capMiddle);
            this->indices.push_back (capStartIdx + segments - 1);
            this->indices.push_back (capStartIdx);

            // Update idx
            this->idx += nverts;
        } // end computeFlatPoly with ux/uy vectors for faces

        void computeFlatPoly (sm::vec<float> vcentre,
                              sm::vec<float> _normal,
                              std::array<float, 3> col,
                              float r = 1.0f, std::int32_t segments = 12)
        {
            // Find random _ux given _normal.
            _normal.renormalize();
            sm::vec<float> rand_vec;
            rand_vec.randomize();
            sm::vec<float> inplane1 = rand_vec.cross (_normal);
            inplane1.renormalize();
            sm::vec<float> inplane2 = _normal.cross (inplane1);
            this->computeFlatPoly (vcentre, inplane1, inplane2, col, r, segments, 0.0f);
        }

        /*!
         * Make a ring of radius r, comprised of flat segments
         *
         * \param ro position of the centre of the ring
         * \param rc The ring colour.
         * \param r Radius of the ring
         * \param t Thickness of the ring
         * \param segments Number of tube segments used to render the ring
         * \param tfm a transform to apply to the points
         */
        void computeRing (sm::vec<float> ro, std::array<float, 3> rc, float r = 1.0f,
                          float t = 0.1f, std::int32_t segments = 12,
                          const sm::mat<float, 4> tfm = sm::mat<float, 4>::identity())
        {
            float r_in = r - (t * 0.5f);
            float r_out = r + (t * 0.5f);
            this->computeRingInOut (ro, rc, r_in, r_out, segments, tfm);
        }

        /*!
         * Make a ring of radius r, comprised of flat segments, specifying inner and outer radii
         *
         * \param ro position of the centre of the ring
         * \param rc The ring colour.
         * \param r_in Inner radius of the ring
         * \param r_out Outer radius of the ring
         * \param segments Number of tube segments used to render the ring
         * \param tfm a transform to apply to the points
         */
        void computeRingInOut (sm::vec<float> ro, std::array<float, 3> rc,
                               float r_in = 1.0f, float r_out = 2.0f, std::int32_t segments = 12,
                               const sm::mat<float, 4> tfm = sm::mat<float, 4>::identity())
        {
            for (std::int32_t j = 0; j < segments; j++) {
                float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                // x and y of inner point
                float xin = r_in * std::cos (segment);
                float yin = r_in * std::sin (segment);
                float xout = r_out * std::cos (segment);
                float yout = r_out * std::sin (segment);
                std::int32_t segjnext = (j + 1) % segments;
                float segnext = sm::mathconst<float>::two_pi * static_cast<float>(segjnext) / segments;
                float xin_n = r_in * std::cos (segnext);
                float yin_n = r_in * std::sin (segnext);
                float xout_n = r_out * std::cos (segnext);
                float yout_n = r_out * std::sin (segnext);

                // Now draw a quad
                sm::vec<float> c4 = { xin, yin, 0.0f };
                sm::vec<float> c3 = { xout, yout, 0.0f };
                sm::vec<float> c2 = { xout_n, yout_n, 0.0f };
                sm::vec<float> c1 = { xin_n, yin_n, 0.0f };
                this->computeFlatQuad (tfm * (ro + c1), tfm * (ro + c2), tfm * (ro + c3), tfm * (ro + c4), rc);
            }
        }

        /*!
         * Make a ring of radius r, comprised of flat segments
         *
         * \param ro position of the centre of the ring
         * \param rc The ring colour.
         * \param mc The mark colour.
         * \param m_centre The centre angle of the mark.
         * \param r Radius of the ring
         * \param t Thickness of the ring
         * \param segments Number of tube segments used to render the ring
         * \param tfm a transform to apply to the points
         */
        void computeMarkedRing (sm::vec<float> ro, std::array<float, 3> rc,
                                std::array<float, 3> mc,
                                float m_centre = 0.0f,
                                float r = 1.0f,
                                float t = 0.1f, std::int32_t segments = 12,
                                const sm::mat<float, 4> tfm = sm::mat<float, 4>::identity())
        {
            float r_in = r - (t * 0.5f);
            float r_out = r + (t * 0.5f);
            this->computeMarkedRingInOut (ro, rc, mc, m_centre, r_in, r_out, segments, tfm);
        }

        /*!
         * Make a ring of radius r, comprised of flat segments, specifying inner and outer radii,
         * which has a section coloured in a second colour.
         *
         * \param ro position of the centre of the ring
         * \param rc The ring colour.
         * \param mc The mark colour.
         * \param m_centre The centre angle of the mark.
         * \param m_num_segs The number of segments to colour either size of the centre angle.
         * \param r_in Inner radius of the ring
         * \param r_out Outer radius of the ring
         * \param segments Number of tube segments used to render the ring
         * \param tfm a transform to apply to the points
         */
        void computeMarkedRingInOut (sm::vec<float> ro, std::array<float, 3> rc,
                                     std::array<float, 3> mc, float m_centre = 0.0f,
                                     float r_in = 1.0f, float r_out = 2.0f, std::int32_t segments = 12,
                                     const sm::mat<float, 4> tfm = sm::mat<float, 4>::identity())
        {
            for (std::int32_t j = 0; j < segments; j++) {
                float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                // x and y of inner point
                float xin = r_in * std::cos (segment);
                float yin = r_in * std::sin (segment);
                float xout = r_out * std::cos (segment);
                float yout = r_out * std::sin (segment);
                std::int32_t segjnext = (j + 1) % segments;
                float segnext = sm::mathconst<float>::two_pi * static_cast<float>(segjnext) / segments;
                float xin_n = r_in * std::cos (segnext);
                float yin_n = r_in * std::sin (segnext);
                float xout_n = r_out * std::cos (segnext);
                float yout_n = r_out * std::sin (segnext);

                // Now draw a quad
                sm::vec<float> c4 = { xin, yin, 0.0f };
                sm::vec<float> c3 = { xout, yout, 0.0f };
                sm::vec<float> c2 = { xout_n, yout_n, 0.0f };
                sm::vec<float> c1 = { xin_n, yin_n, 0.0f };
                if ((m_centre > segment && m_centre <= segnext)
                    || (segment == 0.0f && m_centre == 0.0f)
                    || (segment == 0.0f && m_centre == sm::mathconst<float>::two_pi)) {
                    this->computeFlatQuad (tfm * (ro + c1), tfm * (ro + c2), tfm * (ro + c3), tfm * (ro + c4), mc);
                } else {
                    this->computeFlatQuad (tfm * (ro + c1), tfm * (ro + c2), tfm * (ro + c3), tfm * (ro + c4), rc);
                }
            }
        }

        /*!
         * Sphere, geodesic polygon version.
         *
         * This function creates an object with exactly one OpenGL vertex per 'geometric
         * vertex of the polyhedron'. That means that colouring this object must be
         * achieved by colouring the vertices and faces cannot be coloured
         * distinctly. Pass in a single colour for the initial object. To recolour,
         * modify the content of vertexColors.
         *
         * \tparam F The type used for the polyhedron computation. Use float or double.
         *
         * \param so The sphere offset. Where to place this sphere...
         * \param sc The sphere colour.
         * \param r Radius of the sphere
         * \param iterations how many iterations of the geodesic polygon algo to go
         * through. Determines faces:
         *
         * For 0 iterations, get a geodesic with 20 faces        *0
         * For 1 iterations, get a geodesic with 80 faces
         * For 2 iterations, get a geodesic with 320 faces       *1
         * For 3 iterations, get a geodesic with 1280 faces      *2
         * For 4 iterations, get a geodesic with 5120 faces      *3
         * For 5 iterations, get a geodesic with 20480 faces     *4
         * For 6 iterations, get a geodesic with 81920 faces
         * For 7 iterations, get a geodesic with 327680 faces
         * For 8 iterations, get a geodesic with 1310720 faces
         * For 9 iterations, get a geodesic with 5242880 faces
         *
         * *0: You'll get an icosahedron
         * *1: decent graphical results
         * *2: excellent graphical results
         * *3: You can *just about* see a difference between 4 iterations and 3, but not
         *  between 4 and 5.
         * *4: The iterations limit if F is float (you'll get a runtime error 'vertices
         *  has wrong size' for iterations>5)
         *
         * \return The number of vertices in the generated geodesic sphere
         */
        template<typename F=float>
        std::int32_t computeSphereGeo (sm::vec<float> so, std::array<float, 3> sc, float r = 1.0f, std::int32_t iterations = 2)
        {
            if (iterations < 0) { throw std::runtime_error ("computeSphereGeo: iterations must be positive"); }
            // test if type F is float
            if constexpr (std::is_same<std::decay_t<F>, float>::value == true) {
                if (iterations > 5) {
                    throw std::runtime_error ("computeSphereGeo: For iterations > 5, F needs to be double precision");
                }
            } else {
                if (iterations > 10) {
                    throw std::runtime_error ("computeSphereGeo: This is an abitrary iterations limit (10 gives 20971520 faces)");
                }
            }
            // Note that we need double precision to compute higher iterations of the geodesic (iterations > 5)
            sm::geometry::icosahedral_geodesic<F> geo = sm::geometry::make_icosahedral_geodesic<F> (iterations);

            // Now essentially copy geo into vertex buffers
            for (auto v : geo.poly.vertices) {
                this->vertex_push (v.as_float() * r + so, this->vertexPositions);
                this->vertex_push (v.as_float(), this->vertexNormals);
                this->vertex_push_colour (sc, this->vertexColors);
            }
            for (auto f : geo.poly.faces) {
                this->indices.push_back (this->idx + f[0]);
                this->indices.push_back (this->idx + f[1]);
                this->indices.push_back (this->idx + f[2]);
            }
            // idx is the *vertex index* and should be incremented by the number of vertices in the polyhedron
            std::int32_t n_verts = static_cast<std::int32_t>(geo.poly.vertices.size());
            this->idx += n_verts;

            return n_verts;
        }

        /*!
         * Sphere, geodesic polygon version with coloured faces
         *
         * To colour the faces of this polyhedron, update this->vertexColors (for an
         * example see mplot::GeodesicVisual). To make faces distinctly colourizable, we
         * have to generate 3 OpenGL vertices for each of the geometric vertices in the
         * polyhedron.
         *
         * \tparam F The type used for the polyhedron computation. Use float or double.
         *
         * \param so The sphere offset. Where to place this sphere...
         * \param sc The default colour
         * \param r Radius of the sphere
         * \param iterations how many iterations of the geodesic polygon algo to go
         * through. Determines number of faces
         */
        template<typename F=float>
        std::int32_t computeSphereGeoFaces (sm::vec<float> so, std::array<float, 3> sc, float r = 1.0f, std::int32_t iterations = 2)
        {
            if (iterations < 0) { throw std::runtime_error ("computeSphereGeo: iterations must be positive"); }
            // test if type F is float
            if constexpr (std::is_same<std::decay_t<F>, float>::value == true) {
                if (iterations > 5) {
                    throw std::runtime_error ("computeSphereGeo: For iterations > 5, F needs to be double precision");
                }
            } else {
                if (iterations > 10) {
                    throw std::runtime_error ("computeSphereGeo: This is an abitrary iterations limit (10 gives 20971520 faces)");
                }
            }
            // Note that we need double precision to compute higher iterations of the geodesic (iterations > 5)
            sm::geometry::icosahedral_geodesic<F> geo = sm::geometry::make_icosahedral_geodesic<F> (iterations);
            std::int32_t n_faces = static_cast<std::int32_t>(geo.poly.faces.size());

            for (std::int32_t i = 0; i < n_faces; ++i) { // For each face in the geodesic...
                sm::vec<F, 3> norm = { F{0}, F{0}, F{0} };
                for (auto vtx : geo.poly.faces[i]) { // For each vertex in face...
                    norm += geo.poly.vertices[vtx]; // Add to the face norm
                    this->vertex_push (geo.poly.vertices[vtx].as_float() * r + so, this->vertexPositions);
                }
                sm::vec<float, 3> nf = (norm / F{3}).as_float();
                for (std::int32_t j = 0; j < 3; ++j) { // Faces all have size 3
                    this->vertex_push (nf, this->vertexNormals);
                    this->vertex_push_colour (sc, this->vertexColors); // A default colour
                    this->indices.push_back (this->idx + (3 * i) + j); // indices is vertex index
                }
            }
            // An index for each vertex of each face.
            this->idx += 3 * n_faces;

            return n_faces;
        }

        //! Fast computeSphereGeo, which uses constexpr make_icosahedral_geodesic. The
        //! resulting vertices and faces are NOT in any kind of order, but ok for
        //! plotting, e.g. scatter graph spheres.
        template<typename F=float, std::int32_t iterations = 2>
        std::int32_t computeSphereGeoFast (sm::vec<float> so, std::array<float, 3> sc, float r = 1.0f)
        {
            // test if type F is float
            if constexpr (std::is_same<std::decay_t<F>, float>::value == true) {
                static_assert (iterations <= 5, "computeSphereGeoFast: For iterations > 5, F needs to be double precision");
            } else {
                static_assert (iterations <= 10, "computeSphereGeoFast: This is an abitrary iterations limit (10 gives 20971520 faces)");
            }
            // Note that we need double precision to compute higher iterations of the geodesic (iterations > 5)
            constexpr sm::geometry_ce::icosahedral_geodesic<F, iterations>  geo = sm::geometry_ce::make_icosahedral_geodesic<F, iterations>();

            // Now essentially copy geo into vertex buffers
            for (auto v : geo.poly.vertices) {
                this->vertex_push (v.as_float() * r + so, this->vertexPositions);
                this->vertex_push (v.as_float(), this->vertexNormals);
                this->vertex_push_colour (sc, this->vertexColors);
            }
            for (auto f : geo.poly.faces) {
                this->indices.push_back (this->idx + f[0]);
                this->indices.push_back (this->idx + f[1]);
                this->indices.push_back (this->idx + f[2]);
            }
            // idx is the *vertex index* and should be incremented by the number of vertices in the polyhedron
            std::int32_t n_verts = static_cast<std::int32_t>(geo.poly.vertices.size());
            this->idx += n_verts;

            return n_verts;
        }

        /*!
         * Sphere, 1 colour version.
         *
         * Code for creating a sphere as part of this model. I'll use a sphere at the centre of the arrows.
         *
         * \param so The sphere offset. Where to place this sphere...
         * \param sc The sphere colour.
         * \param r Radius of the sphere
         * \param rings Number of rings used to render the sphere
         * \param segments Number of segments used to render the sphere
         *
         * Number of faces should be (2 + rings) * segments
         */
        void computeSphere (sm::vec<float> so, std::array<float, 3> sc,
                            float r = 1.0f, std::int32_t rings = 10, std::int32_t segments = 12)
        {
            // First cap, draw as a triangle fan, but record indices so that
            // we only need a single call to glDrawElements.
            float rings0 = -sm::mathconst<float>::pi_over_2;
            float _z0  = std::sin(rings0);
            float z0  = r * _z0;
            float r0 =  std::cos(rings0);
            float rings1 = sm::mathconst<float>::pi * (-0.5f + 1.0f / rings);
            float _z1 = std::sin(rings1);
            float z1 = r * _z1;
            float r1 = std::cos(rings1);
            // Push the central point
            this->vertex_push (so[0]+0.0f, so[1]+0.0f, so[2]+z0, this->vertexPositions);
            this->vertex_push (0.0f, 0.0f, -1.0f, this->vertexNormals);
            this->vertex_push_colour (sc, this->vertexColors);

            std::uint32_t capMiddle = this->idx++;
            std::uint32_t ringStartIdx = this->idx;
            std::uint32_t lastRingStartIdx = this->idx;

            bool firstseg = true;
            for (std::int32_t j = 0; j < segments; j++) {
                float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                float x = std::cos(segment);
                float y = std::sin(segment);

                float _x1 = x*r1;
                float x1 = _x1*r;
                float _y1 = y*r1;
                float y1 = _y1*r;

                this->vertex_push (so[0]+x1, so[1]+y1, so[2]+z1, this->vertexPositions);
                this->vertex_push (_x1, _y1, _z1, this->vertexNormals);
                this->vertex_push_colour (sc, this->vertexColors);

                if (!firstseg) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (this->idx-1);
                    this->indices.push_back (this->idx++);
                } else {
                    this->idx++;
                    firstseg = false;
                }
            }
            this->indices.push_back (capMiddle);
            this->indices.push_back (this->idx-1);
            this->indices.push_back (capMiddle+1);

            // Now add the triangles around the rings
            for (std::int32_t i = 2; i < rings; i++) {

                rings0 = sm::mathconst<float>::pi * (-0.5f + static_cast<float>(i) / rings);
                _z0  = std::sin(rings0);
                z0  = r * _z0;
                r0 =  std::cos(rings0);

                for (std::int32_t j = 0; j < segments; j++) {

                    // "current" segment
                    float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                    float x = std::cos(segment);
                    float y = std::sin(segment);

                    // One vertex per segment
                    float _x0 = x*r0;
                    float x0 = _x0*r;
                    float _y0 = y*r0;
                    float y0 = _y0*r;

                    // NB: Only add ONE vertex per segment. ALREADY have the first ring!
                    this->vertex_push (so[0]+x0, so[1]+y0, so[2]+z0, this->vertexPositions);
                    // The vertex normal of a vertex that makes up a sphere is
                    // just a normal vector in the direction of the vertex.
                    this->vertex_push (_x0, _y0, _z0, this->vertexNormals);
                    this->vertex_push_colour (sc, this->vertexColors);

                    if (j == segments - 1) {
                        // Last vertex is back to the start
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (lastRingStartIdx+segments);
                    } else {
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (this->idx);
                    }
                }
                lastRingStartIdx += segments;
            }

            // bottom cap
            rings0 = sm::mathconst<float>::pi_over_2;
            _z0  = std::sin(rings0);
            z0  = r * _z0;
            r0 =  std::cos(rings0);
            // Push the central point of the bottom cap
            this->vertex_push (so[0]+0.0f, so[1]+0.0f, so[2]+z0, this->vertexPositions);
            this->vertex_push (0.0f, 0.0f, 1.0f, this->vertexNormals);
            this->vertex_push_colour (sc, this->vertexColors);
            capMiddle = this->idx++;
            firstseg = true;
            // No more vertices to push, just do the indices for the bottom cap
            ringStartIdx = lastRingStartIdx;
            for (std::int32_t j = 0; j < segments; j++) {
                if (j != segments - 1) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx++);
                    this->indices.push_back (ringStartIdx);
                } else {
                    // Last segment
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx);
                    this->indices.push_back (lastRingStartIdx);
                }
            }
        } // end of sphere calculation

        /*!
         * Sphere, two colour version.
         *
         * Code for creating a sphere as part of this model. I'll use a sphere at the
         * centre of the arrows.
         *
         * \param so The sphere offset. Where to place this sphere...
         * \param sc The sphere colour.
         * \param sc2 The sphere's second colour - used for cap and first ring
         * \param r Radius of the sphere
         * \param rings Number of rings used to render the sphere
         * \param segments Number of segments used to render the sphere
         */
        void computeSphere (sm::vec<float> so, std::array<float, 3> sc, std::array<float, 3> sc2,
                            float r = 1.0f, std::int32_t rings = 10, std::int32_t segments = 12)
        {
            // First cap, draw as a triangle fan, but record indices so that
            // we only need a single call to glDrawElements.
            float rings0 = -sm::mathconst<float>::pi_over_2;
            float _z0  = std::sin(rings0);
            float z0  = r * _z0;
            float r0 =  std::cos(rings0);
            float rings1 = sm::mathconst<float>::pi * (-0.5f + 1.0f / rings);
            float _z1 = std::sin(rings1);
            float z1 = r * _z1;
            float r1 = std::cos(rings1);
            // Push the central point
            this->vertex_push (so[0]+0.0f, so[1]+0.0f, so[2]+z0, this->vertexPositions);
            this->vertex_push (0.0f, 0.0f, -1.0f, this->vertexNormals);
            this->vertex_push_colour (sc2, this->vertexColors);

            std::uint32_t capMiddle = this->idx++;
            std::uint32_t ringStartIdx = this->idx;
            std::uint32_t lastRingStartIdx = this->idx;

            bool firstseg = true;
            for (std::int32_t j = 0; j < segments; j++) {
                float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                float x = std::cos(segment);
                float y = std::sin(segment);

                float _x1 = x*r1;
                float x1 = _x1*r;
                float _y1 = y*r1;
                float y1 = _y1*r;

                this->vertex_push (so[0]+x1, so[1]+y1, so[2]+z1, this->vertexPositions);
                this->vertex_push (_x1, _y1, _z1, this->vertexNormals);
                this->vertex_push_colour (sc2, this->vertexColors);

                if (!firstseg) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (this->idx-1);
                    this->indices.push_back (this->idx++);
                } else {
                    this->idx++;
                    firstseg = false;
                }
            }
            this->indices.push_back (capMiddle);
            this->indices.push_back (this->idx-1);
            this->indices.push_back (capMiddle+1);

            // Now add the triangles around the rings
            for (std::int32_t i = 2; i < rings; i++) {

                rings0 = sm::mathconst<float>::pi * (-0.5f + static_cast<float>(i) / rings);
                _z0  = std::sin(rings0);
                z0  = r * _z0;
                r0 =  std::cos(rings0);

                for (std::int32_t j = 0; j < segments; j++) {

                    // "current" segment
                    float segment = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                    float x = std::cos(segment);
                    float y = std::sin(segment);

                    // One vertex per segment
                    float _x0 = x*r0;
                    float x0 = _x0*r;
                    float _y0 = y*r0;
                    float y0 = _y0*r;

                    // NB: Only add ONE vertex per segment. ALREADY have the first ring!
                    this->vertex_push (so[0]+x0, so[1]+y0, so[2]+z0, this->vertexPositions);
                    // The vertex normal of a vertex that makes up a sphere is
                    // just a normal vector in the direction of the vertex.
                    this->vertex_push (_x0, _y0, _z0, this->vertexNormals);
                    if (i == 2 || i > (rings-2)) {
                        this->vertex_push_colour(sc2, this->vertexColors);
                    } else {
                        this->vertex_push_colour (sc, this->vertexColors);
                    }
                    if (j == segments - 1) {
                        // Last vertex is back to the start
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (lastRingStartIdx+segments);
                    } else {
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (this->idx);
                    }
                }
                lastRingStartIdx += segments;
            }

            // bottom cap
            rings0 = sm::mathconst<float>::pi_over_2;
            _z0  = std::sin(rings0);
            z0  = r * _z0;
            r0 =  std::cos(rings0);
            // Push the central point of the bottom cap
            this->vertex_push (so[0]+0.0f, so[1]+0.0f, so[2]+z0, this->vertexPositions);
            this->vertex_push (0.0f, 0.0f, 1.0f, this->vertexNormals);
            this->vertex_push_colour (sc2, this->vertexColors);
            capMiddle = this->idx++;
            firstseg = true;
            // No more vertices to push, just do the indices for the bottom cap
            ringStartIdx = lastRingStartIdx;
            for (std::int32_t j = 0; j < segments; j++) {
                if (j != segments - 1) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx++);
                    this->indices.push_back (ringStartIdx);
                } else {
                    // Last segment
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx);
                    this->indices.push_back (lastRingStartIdx);
                }
            }
        }

        /*!
         * Compute an ellipsoid surface of the form x*x/a*a + y*y/b*b + z*z/c*c = 1
         *
         * so is the offset position for the ellipsoid
         *
         * sc is the colour at one end of the z axis
         *
         * sc2 is the colour at the other end
         *
         * abc are the three ellipsoid parameters
         *
         * rings is the number of rings along the z axis
         *
         * segments is the number of segments in each ring along the z axis
         *
         * tr transform matrix to apply to each point in the ellipse (applied before so is applied
         * as a transform)
         */
        void computeEllipsoid (sm::vec<float> so,
                               std::array<float, 3> sc,
                               std::array<float, 3> sc2,
                               sm::vec<float> abc,
                               std::int32_t rings = 10, std::int32_t segments = 12,
                               sm::mat<float, 4> tr = sm::mat<float, 4>::identity())
        {
            // We have two angular parameters t and t2. t in range 0-2pi and t2 in range 0-pi. t
            // gives the 'xy' ellipse; t2 gives the change in size of the xy ellipse as the z axis
            // is traversed.
            float t = 0.0f;
            float t2 = 0.0f;
            // used computing normals
            sm::vec<float> two_over_abcsq = 2.0f / abc.sq();
            // Holding the coordinates of each point on the ellipsoid as we compute it
            sm::vec<float> p = {};
            // The normal vector
            sm::vec<float> n = {};

            // sm::vec versions of the colours
            sm::vec<float> _sc = {};
            _sc.set_from (sc);
            sm::vec<float> _sc2 = {};
            _sc2.set_from (sc2);

            // Push the central point
            p = { 0, 0, abc[2] };
            this->vertex_push (so + (tr * p).less_one_dim(), this->vertexPositions);
            n = { 0, 0, 1 };
            this->vertex_push (n, this->vertexNormals);
            this->vertex_push_colour (_sc, this->vertexColors);

            std::uint32_t capMiddle = this->idx++;
            std::uint32_t ringStartIdx = this->idx;
            std::uint32_t lastRingStartIdx = this->idx;

            t2 = sm::mathconst<float>::pi / rings;
            p[2] = abc[2] * std::cos(t2);

            bool firstseg = true;
            for (std::int32_t j = 0; j < segments; j++) {

                t = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                p[0] = abc[0] * std::cos(t) * std::sin(t2);
                p[1] = abc[1] * std::sin(t) * std::sin(t2);

                sm::vec<> pp = (tr * p).less_one_dim();
                this->vertex_push (so + pp, this->vertexPositions);

                n = (tr * (p * two_over_abcsq)).less_one_dim();
                n.renormalize();
                this->vertex_push (n, this->vertexNormals);

                sm::vec<float> sc_ring = _sc * (1.0f - 1.0f / rings)  + _sc2 * 1.0f / rings;
                this->vertex_push_colour (sc_ring, this->vertexColors);

                if (!firstseg) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (this->idx-1);
                    this->indices.push_back (this->idx++);
                } else {
                    this->idx++;
                    firstseg = false;
                }
            }
            this->indices.push_back (capMiddle);
            this->indices.push_back (this->idx-1);
            this->indices.push_back (capMiddle+1);

            // Now add the triangles around the rings
            for (std::int32_t i = 2; i < rings; i++) {

                t2 = sm::mathconst<float>::pi * (static_cast<float>(i) / rings);
                p[2] = abc[2] * std::cos(t2);

                sm::vec<float> sc_ring = _sc * (1.0f - static_cast<float>(i) / rings)  + _sc2 * static_cast<float>(i) / rings;

                for (std::int32_t j = 0; j < segments; j++) {

                    // "current" segment
                    t = sm::mathconst<float>::two_pi * static_cast<float>(j) / segments;
                    p[0] = abc[0] * std::cos(t) * std::sin(t2);
                    p[1] = abc[1] * std::sin(t) * std::sin(t2);

                    // NB: Only add ONE vertex per segment. ALREADY have the first ring!
                    sm::vec<> pp = (tr * p).less_one_dim();
                    this->vertex_push (so + pp, this->vertexPositions);
                    // The vertex normal of a vertex that makes up a sphere is
                    // just a normal vector in the direction of the vertex.
                    n = (tr * (p * two_over_abcsq)).less_one_dim();
                    n.renormalize();
                    this->vertex_push (n, this->vertexNormals);

                    this->vertex_push_colour (sc_ring, this->vertexColors);

                    if (j == segments - 1) {
                        // Last vertex is back to the start
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (lastRingStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (lastRingStartIdx+segments);
                    } else {
                        this->indices.push_back (ringStartIdx++);
                        this->indices.push_back (this->idx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (ringStartIdx);
                        this->indices.push_back (this->idx++);
                        this->indices.push_back (this->idx);
                    }
                }
                lastRingStartIdx += segments;
            }

            // bottom cap

            // Push the central point of the bottom cap
            p = { 0, 0, -abc[2] };
            this->vertex_push (so + (tr * p).less_one_dim(), this->vertexPositions);
            n = { 0, 0, -1 };
            this->vertex_push (n, this->vertexNormals);
            this->vertex_push_colour (_sc2, this->vertexColors);
            capMiddle = this->idx++;
            firstseg = true;
            // No more vertices to push, just do the indices for the bottom cap
            ringStartIdx = lastRingStartIdx;
            for (std::int32_t j = 0; j < segments; j++) {
                if (j != segments - 1) {
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx++);
                    this->indices.push_back (ringStartIdx);
                } else {
                    // Last segment
                    this->indices.push_back (capMiddle);
                    this->indices.push_back (ringStartIdx);
                    this->indices.push_back (lastRingStartIdx);
                }
            }
        }

        /*!
         * Compute vertices for an icosahedron.
         */
        void computeIcosahedron (sm::vec<float> centre,
                                 std::array<std::array<float, 3>, 20> face_colours,
                                 float r = 1.0f) // radius or side length?
        {
            sm::geometry::polyhedron<float> ico = sm::geometry::icosahedron<float>();

            for (std::int32_t j = 0; j < 20; ++j) {
                // Compute the face normal
                sm::vec<float, 3> norml = (ico.vertices[ico.faces[j][0]] + ico.vertices[ico.faces[j][1]] + ico.vertices[ico.faces[j][2]])/3.0f;
                this->vertex_push (centre + (ico.vertices[ico.faces[j][0]] * r), this->vertexPositions);
                this->vertex_push (centre + (ico.vertices[ico.faces[j][1]] * r), this->vertexPositions);
                this->vertex_push (centre + (ico.vertices[ico.faces[j][2]] * r), this->vertexPositions);
                for (std::int32_t i = 0; i < 3; ++i) {
                    this->vertex_push (norml, this->vertexNormals);
                    this->vertex_push_colour (face_colours[j], this->vertexColors);
                }
                // Indices...
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+1);
                this->indices.push_back (this->idx+2);
                this->idx += 3;
            }
        }

        /*!
         * Create a cone.
         *
         * \param centre The centre of the cone - would be the end of the line
         *
         * \param tip The tip of the cone
         *
         * \param ringoffset Move the ring forwards or backwards along the vector from
         * \a centre to \a tip. This is positive or negative proportion of tip - centre.
         *
         * \param col The cone colour
         *
         * \param r Radius of the ring
         *
         * \param segments Number of segments used to render the tube
         */
        void computeCone (sm::vec<float> centre,
                          sm::vec<float> tip,
                          float ringoffset,
                          std::array<float, 3> col,
                          float r = 1.0f, std::int32_t segments = 12)
        {
            // Cone is drawn as a base ring around a centre-of-the-base vertex, an
            // intermediate ring which is on the base ring, but has different normals, a
            // 'ring' around the tip (with suitable normals) and a 'tip' vertex

            sm::vec<float> vbase = centre;
            sm::vec<float> vtip = tip;
            sm::vec<float> v = vtip - vbase;
            v.renormalize();

            // circle in a plane defined by a point and a normal
            sm::vec<float> rand_vec;
            rand_vec.randomize();
            sm::vec<float> inplane = rand_vec.cross(v);
            inplane.renormalize();
            sm::vec<float> v_x_inplane = v.cross(inplane);

            // Push the central point of the start cap - this is at location vstart
            this->vertex_push (vbase, this->vertexPositions);
            this->vertex_push (-v, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            // Base ring with normals in direction -v
            for (std::int32_t j = 0; j < segments; j++) {
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r;
                // Subtract the vector which makes this circle
                c = c + (v * ringoffset);
                this->vertex_push (vbase+c, this->vertexPositions);
                this->vertex_push (-v, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
            }

            // Intermediate ring of vertices around/aligned with the base ring with normals in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r;
                c = c + (v * ringoffset);
                this->vertex_push (vbase+c, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
            }

            // Intermediate ring of vertices around the tip with normals direction c
            for (std::int32_t j = 0; j < segments; j++) {
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c = inplane * std::sin(t) * r + v_x_inplane * std::cos(t) * r;
                c = c + (v * ringoffset);
                this->vertex_push (vtip, this->vertexPositions);
                c.renormalize();
                this->vertex_push (c, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
            }

            // Push tip vertex as the last vertex, normal is in direction v
            this->vertex_push (vtip, this->vertexPositions);
            this->vertex_push (v, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            // Number of vertices = segments * 3 + 2.
            std::int32_t nverts = segments * 3 + 2;

            // After creating vertices, push all the indices.
            std::uint32_t capMiddle = this->idx;
            std::uint32_t capStartIdx = this->idx + 1;
            std::uint32_t endMiddle = this->idx + static_cast<std::uint32_t>(nverts) - 1u;
            std::uint32_t endStartIdx = capStartIdx;

            // Base of the cone
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (capMiddle);
                this->indices.push_back (capStartIdx + j);
                this->indices.push_back (capStartIdx + 1 + j);
            }
            // Last tri of base
            this->indices.push_back (capMiddle);
            this->indices.push_back (capStartIdx + segments - 1);
            this->indices.push_back (capStartIdx);

            // Middle sections
            for (std::int32_t lsection = 0; lsection < 2; ++lsection) {
                capStartIdx = this->idx + 1 + lsection*segments;
                endStartIdx = capStartIdx + segments;
                for (std::int32_t j = 0; j < segments; j++) {
                    // Triangle 1:
                    this->indices.push_back (capStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + 1 + j);
                    }
                    this->indices.push_back (endStartIdx + j);
                    // Triangle 2:
                    this->indices.push_back (endStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (endStartIdx);
                    } else {
                        this->indices.push_back (endStartIdx + 1 + j);
                    }
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + j + 1);
                    }
                }
            }

            // tip
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (endMiddle);
                this->indices.push_back (endStartIdx + j);
                this->indices.push_back (endStartIdx + 1 + j);
            }
            // Last triangle of tip
            this->indices.push_back (endMiddle);
            this->indices.push_back (endStartIdx + segments - 1);
            this->indices.push_back (endStartIdx);

            // Update idx
            this->idx += nverts;
        } // end of cone calculation

        //! Compute a line with a single colour
        void computeLine (sm::vec<float> start, sm::vec<float> end,
                          sm::vec<float> _uz,
                          std::array<float, 3> col,
                          float w = 0.1f, float thickness = 0.01f, float shorten = 0.0f)
        {
            this->computeLine (start, end, _uz, col, col, w, thickness, shorten);
        }

        /*!
         * Create a line from \a start to \a end, with width \a w and a colour which
         * transitions from the colour \a colStart to \a colEnd. The thickness of the
         * line in the z direction is \a thickness
         *
         * \param start The start of the tube
         * \param end The end of the tube
         * \param _uz Dirn of z (up) axis for end face of line. Should be normalized.
         * \param colStart The tube staring colour
         * \param colEnd The tube's ending colour
         * \param w width of line
         * \param thickness The thickness/depth of the line in uy direction
         * \param shorten An amount by which to shorten the length of the line at each end.
         */
        void computeLine (sm::vec<float> start, sm::vec<float> end,
                          sm::vec<float> _uz,
                          std::array<float, 3> colStart, std::array<float, 3> colEnd,
                          float w = 0.1f, float thickness = 0.01f, float shorten = 0.0f)
        {
            // There are always 8 segments for this line object, 2 at each of 4 corners
            const std::int32_t segments = 8;

            // The vector from start to end defines direction of the tube
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;
            sm::vec<float> v = vend - vstart;
            v.renormalize();

            // If shorten is not 0, then modify vstart and vend
            if (shorten > 0.0f) {
                vstart = start + v * shorten;
                vend = end - v * shorten;
            }

            // vv is normal to v and _uz
            sm::vec<float> vv = v.cross(_uz);
            vv.renormalize();

            // Push the central point of the start cap - this is at location vstart
            this->vertex_push (vstart, this->vertexPositions);
            this->vertex_push (-v, this->vertexNormals);
            this->vertex_push_colour (colStart, this->vertexColors);

            // Compute the 'face angles' that will give the correct width and thickness for the line
            std::array<float, 8> angles;
            float w_ = w * 0.5f;
            float d_ = thickness * 0.5f;
            float r = std::sqrt (w_ * w_ + d_ * d_);
            angles[0] = std::acos (w_ / r);
            angles[1] = angles[0];
            angles[2] = sm::mathconst<float>::pi - angles[0];
            angles[3] = angles[2];
            angles[4] = sm::mathconst<float>::pi + angles[0];
            angles[5] = angles[4];
            angles[6] = sm::mathconst<float>::two_pi - angles[0];
            angles[7] = angles[6];
            // The normals for the vertices around the line
            std::array<sm::vec<float>, 8> norms = { vv, _uz, _uz, -vv, -vv, -_uz, -_uz, vv };

            // Start cap vertices (a triangle fan)
            for (std::int32_t j = 0; j < segments; j++) {
                sm::vec<float> c = _uz * std::sin(angles[j]) * r + vv * std::cos(angles[j]) * r;
                this->vertex_push (vstart+c, this->vertexPositions);
                this->vertex_push (-v, this->vertexNormals);
                this->vertex_push_colour (colStart, this->vertexColors);
            }

            // Intermediate, near start cap. Normals point outwards. Need Additional vertices
            for (std::int32_t j = 0; j < segments; j++) {
                sm::vec<float> c = _uz * std::sin(angles[j]) * r + vv * std::cos(angles[j]) * r;
                this->vertex_push (vstart+c, this->vertexPositions);
                this->vertex_push (norms[j], this->vertexNormals);
                this->vertex_push_colour (colStart, this->vertexColors);
            }

            // Intermediate, near end cap. Normals point in direction c
            for (std::int32_t j = 0; j < segments; j++) {
                sm::vec<float> c = _uz * std::sin(angles[j]) * r + vv * std::cos(angles[j]) * r;
                this->vertex_push (vend+c, this->vertexPositions);
                this->vertex_push (norms[j], this->vertexNormals);
                this->vertex_push_colour (colEnd, this->vertexColors);
            }

            // Bottom cap vertices
            for (std::int32_t j = 0; j < segments; j++) {
                sm::vec<float> c = _uz * std::sin(angles[j]) * r + vv * std::cos(angles[j]) * r;
                this->vertex_push (vend+c, this->vertexPositions);
                this->vertex_push (v, this->vertexNormals);
                this->vertex_push_colour (colEnd, this->vertexColors);
            }

            // Bottom cap. Push centre vertex as the last vertex.
            this->vertex_push (vend, this->vertexPositions);
            this->vertex_push (v, this->vertexNormals);
            this->vertex_push_colour (colEnd, this->vertexColors);

            // Number of vertices = segments * 4 + 2.
            std::int32_t nverts = (segments * 4) + 2;

            // After creating vertices, push all the indices.
            std::uint32_t capMiddle = this->idx;
            std::uint32_t capStartIdx = this->idx + 1u;
            std::uint32_t endMiddle = this->idx + static_cast<std::uint32_t>(nverts) - 1u;
            std::uint32_t endStartIdx = capStartIdx + (3u * segments);

            // Start cap indices
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (capMiddle);
                this->indices.push_back (capStartIdx + j);
                this->indices.push_back (capStartIdx + 1 + j);
            }
            // Last one
            this->indices.push_back (capMiddle);
            this->indices.push_back (capStartIdx + segments - 1);
            this->indices.push_back (capStartIdx);

            // Middle sections
            for (std::int32_t lsection = 0; lsection < 3; ++lsection) {
                capStartIdx = this->idx + 1 + lsection*segments;
                endStartIdx = capStartIdx + segments;
                for (std::int32_t j = 0; j < segments; j++) {
                    this->indices.push_back (capStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + 1 + j);
                    }
                    this->indices.push_back (endStartIdx + j);
                    this->indices.push_back (endStartIdx + j);
                    if (j == (segments-1)) {
                        this->indices.push_back (endStartIdx);
                    } else {
                        this->indices.push_back (endStartIdx + 1 + j);
                    }
                    if (j == (segments-1)) {
                        this->indices.push_back (capStartIdx);
                    } else {
                        this->indices.push_back (capStartIdx + j + 1);
                    }
                }
            }

            // bottom cap
            for (std::int32_t j = 0; j < segments-1; j++) {
                this->indices.push_back (endMiddle);
                this->indices.push_back (endStartIdx + j);
                this->indices.push_back (endStartIdx + 1 + j);
            }
            this->indices.push_back (endMiddle);
            this->indices.push_back (endStartIdx + segments - 1);
            this->indices.push_back (endStartIdx);

            // Update idx
            this->idx += nverts;
        } // end computeLine

        // Like computeLine, but this line has no thickness.
        void computeFlatLine (sm::vec<float> start, sm::vec<float> end,
                              sm::vec<float> _uz,
                              std::array<float, 3> col,
                              float w = 0.1f, float shorten = 0.0f)
        {
            // The vector from start to end defines direction of the tube
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;
            sm::vec<float> v = vend - vstart;
            v.renormalize();

            // If shorten is not 0, then modify vstart and vend
            if (shorten > 0.0f) {
                vstart = start + v * shorten;
                vend = end - v * shorten;
            }

            // vv is normal to v and _uz
            sm::vec<float> vv = v.cross(_uz);
            vv.renormalize();

            // corners of the line, and the start angle is determined from vv and w
            sm::vec<float> ww = vv * w * 0.5f;
            sm::vec<float> c1 = vstart + ww;
            sm::vec<float> c2 = vstart - ww;
            sm::vec<float> c3 = vend - ww;
            sm::vec<float> c4 = vend + ww;

            this->vertex_push (c1, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c2, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c3, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c4, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            // Number of vertices = segments * 4 + 2.
            std::int32_t nverts = 4;

            // After creating vertices, push all the indices.
            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+1);
            this->indices.push_back (this->idx+2);

            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+2);
            this->indices.push_back (this->idx+3);

            // Update idx
            this->idx += nverts;

        } // end computeFlatLine

        // Like computeFlatLine but with option to add rounded start/end caps (I lazily
        // draw a whole circle around start/end to achieve this, rather than figuring
        // out a semi-circle).
        void computeFlatLineRnd (sm::vec<float> start, sm::vec<float> end,
                                 sm::vec<float> _uz,
                                 std::array<float, 3> col,
                                 float w = 0.1f, float shorten = 0.0f, bool startcaps = true, bool endcaps = true)
        {
            // The vector from start to end defines direction of the tube
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;
            sm::vec<float> v = vend - vstart;
            v.renormalize();

            // If shorten is not 0, then modify vstart and vend
            if (shorten > 0.0f) {
                vstart = start + v * shorten;
                vend = end - v * shorten;
            }

            // vv is normal to v and _uz
            sm::vec<float> vv = v.cross(_uz);
            vv.renormalize();

            // corners of the line, and the start angle is determined from vv and w
            sm::vec<float> ww = vv * w * 0.5f;
            sm::vec<float> c1 = vstart + ww;
            sm::vec<float> c2 = vstart - ww;
            sm::vec<float> c3 = vend - ww;
            sm::vec<float> c4 = vend + ww;

            std::int32_t segments = 12;
            float r = 0.5f * w;
            std::uint32_t startvertices = 0u;
            if (startcaps) {
                // Push the central point of the start cap - this is at location vstart
                this->vertex_push (vstart, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
                ++startvertices;
                // Start cap vertices (a triangle fan)
                for (std::int32_t j = 0; j < segments; j++) {
                    float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                    sm::vec<float> c = { std::sin(t) * r, std::cos(t) * r, 0.0f };
                    this->vertex_push (vstart+c, this->vertexPositions);
                    this->vertex_push (_uz, this->vertexNormals);
                    this->vertex_push_colour (col, this->vertexColors);
                    ++startvertices;
                }
            }

            this->vertex_push (c1, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c2, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c3, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c4, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            std::uint32_t endvertices = 0u;
            if (endcaps) {
                // Push the central point of the end cap - this is at location vend
                this->vertex_push (vend, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
                ++endvertices;
                // End cap vertices (a triangle fan)
                for (std::int32_t j = 0; j < segments; j++) {
                    float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                    sm::vec<float> c = { std::sin(t) * r, std::cos(t) * r, 0.0f };
                    this->vertex_push (vend+c, this->vertexPositions);
                    this->vertex_push (_uz, this->vertexNormals);
                    this->vertex_push_colour (col, this->vertexColors);
                    ++endvertices;
                }
            }

            // After creating vertices, push all the indices.

            if (startcaps) { // prolly startcaps, for flexibility
                std::uint32_t topcap = this->idx;
                for (std::int32_t j = 0; j < segments; j++) {
                    std::int32_t inc1 = 1+j;
                    std::int32_t inc2 = 1+((j+1)%segments);
                    this->indices.push_back (topcap);
                    this->indices.push_back (topcap+inc1);
                    this->indices.push_back (topcap+inc2);
                }
                this->idx += startvertices;
            }

            // The line itself
            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+1);
            this->indices.push_back (this->idx+2);
            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+2);
            this->indices.push_back (this->idx+3);
            // Update idx
            this->idx += 4;

            if (endcaps) {
                std::uint32_t botcap = this->idx;
                for (std::int32_t j = 0; j < segments; j++) {
                    std::int32_t inc1 = 1+j;
                    std::int32_t inc2 = 1+((j+1)%segments);
                    this->indices.push_back (botcap);
                    this->indices.push_back (botcap+inc1);
                    this->indices.push_back (botcap+inc2);
                }
                this->idx += endvertices;
            }
        } // end computeFlatLine

        /*!
         * Like computeFlatLine, but this line has no thickness and you can provide the
         * previous and next data points so that this line, the previous line and the
         * next line can line up perfectly without drawing a circular rounded 'end cap'!
         *
         * This code assumes that the coordinates prev, start, end, next all lie on a 2D
         * plane normal to _uz. In fact, the 3D coordinates start, end, prev and next
         * will all be projected onto the plane defined by _uz, so that they can be
         * reduced to 2D coordinates. This then allows crossing points of lines to be
         * computed.
         *
         * If you want to make a ribbon between points that do *not* lie on a 2D plane,
         * you'll need to write another graphics primitive function.
         */
        void computeFlatLine (sm::vec<float> start, sm::vec<float> end,
                              sm::vec<float> prev, sm::vec<float> next,
                              sm::vec<float> _uz,
                              std::array<float, 3> col,
                              float w = 0.1f)
        {
            // Corner coordinates for this line section
            sm::vec<float> c1 = { 0.0f };
            sm::vec<float> c2 = { 0.0f };
            sm::vec<float> c3 = { 0.0f };
            sm::vec<float> c4 = { 0.0f };

            // Ensure _uz is a unit vector
            sm::vec<float> __uz = _uz;
            __uz.renormalize();

            // First find the rotation to make __uz into the actual unit z dirn
            sm::quaternion<float> rotn;
            sm::vec<float> basis_rotn_axis = __uz.cross (sm::vec<>::uz());
            if (basis_rotn_axis.length() > 0.0f) {
                float basis_rotn_angle = __uz.angle (sm::vec<>::uz(), basis_rotn_axis);
                rotn.rotate (basis_rotn_axis, basis_rotn_angle);
            } // else nothing to do  - basis rotn is null

            // Transform so that start is the origin
            // sm::vec<float> s_o = { 0.0f }; // by defn
            sm::vec<float> e_o = end - start;
            sm::vec<float> p_o = prev - start;
            sm::vec<float> n_o = next - start;

            // Apply basis rotation just to the end point. e_b: 'end point in rotated basis'
            sm::vec<float> e_b = rotn * e_o;

            // Use the vector from start to end as the in-plane x dirn. Do this AFTER
            // first coord rotn.  In other words: find the rotation about the new unit z
            // direction to force the end point to be on the x axis
            sm::vec<float> plane_x = e_b; // - s_b but s_b is (0,0,0) by defn
            plane_x.renormalize();
            sm::vec<float> plane_y = sm::vec<>::uz().cross (plane_x);
            plane_y.renormalize();
            // Find the in-plane coordinates in the rotated plane system
            sm::vec<float> e_p = { plane_x.dot (e_b), plane_y.dot (e_b), sm::vec<>::uz().dot (e_b) };

            // One epsilon is exacting
            if (std::abs(e_p[2]) > std::numeric_limits<float>::epsilon()) {
                throw std::runtime_error ("uz not orthogonal to the line start -> end?");
            }

            // From e_p and e_b (which should both be in a 2D plane) figure out what
            // angle of rotation brings e_b into the x axis
            float inplane_rotn_angle = e_b.angle (e_p, sm::vec<>::uz());
            sm::quaternion<float> inplane_rotn (sm::vec<>::uz(), inplane_rotn_angle);

            // Apply the in-plane rotation to the basis rotation
            rotn.premultiply (inplane_rotn);

            // Transform points
            sm::vec<float> p_p = rotn * p_o;
            sm::vec<float> n_p = rotn * n_o;
            //vec<float> s_p = rotn * s_o; // not necessary, s_p = (0,0,0) by defn

            // Line crossings time.
            sm::vec<float, 2> c1_p = { 0.0f }; // 2D crossing coords that we're going to find
            sm::vec<float, 2> c2_p = { 0.0f };
            sm::vec<float, 2> c3_p = e_p.less_one_dim();
            sm::vec<float, 2> c4_p = e_p.less_one_dim();

            // 3 lines on each side. l_p, l_c (current) and l_n. Each has two ends. l_p_1, l_p_2 etc.

            // 'prev' 'cur' and 'next' vectors
            sm::vec<float, 2> p_vec = (/*s_p*/ -p_p).less_one_dim();
            sm::vec<float, 2> c_vec = e_p.less_one_dim();
            sm::vec<float, 2> n_vec = (n_p - e_p).less_one_dim();

            sm::vec<float, 2> p_ortho = (/*s_p*/ - p_p).cross (sm::vec<>::uz()).less_one_dim();
            p_ortho.renormalize();
            sm::vec<float, 2> c_ortho = (e_p /*- s_p*/).cross (sm::vec<>::uz()).less_one_dim();
            c_ortho.renormalize();
            sm::vec<float, 2> n_ortho = (n_p - e_p).cross (sm::vec<>::uz()).less_one_dim();
            n_ortho.renormalize();

            const float hw = w / 2.0f;

            sm::vec<float, 2> l_p_1 = p_p.less_one_dim() + (p_ortho * hw) - p_vec; // makes it 3 times as long as the line.
            sm::vec<float, 2> l_p_2 = /*s_p.less_one_dim() +*/ (p_ortho * hw) + p_vec;
            sm::vec<float, 2> l_c_1 = /*s_p.less_one_dim() +*/ (c_ortho * hw) - c_vec;
            sm::vec<float, 2> l_c_2 = e_p.less_one_dim() + (c_ortho * hw) + c_vec;
            sm::vec<float, 2> l_n_1 = e_p.less_one_dim() + (n_ortho * hw) - n_vec;
            sm::vec<float, 2> l_n_2 = n_p.less_one_dim() + (n_ortho * hw) + n_vec;

            std::bitset<2> isect = sm::geometry::segments_intersect<float> (l_p_1, l_p_2, l_c_1, l_c_2);
            if (isect.test(0) == true && isect.test(1) == false) { // test for intersection but not colinear
                c1_p = sm::geometry::crossing_point (l_p_1, l_p_2, l_c_1, l_c_2);
            } else if (isect.test(0) == true && isect.test(1) == true) {
                c1_p = /*s_p.less_one_dim() +*/ (c_ortho * hw);
            } else { // no intersection. prev could have been start
                c1_p = /*s_p.less_one_dim() +*/ (c_ortho * hw);
            }
            isect = sm::geometry::segments_intersect<float> (l_c_1, l_c_2, l_n_1, l_n_2);
            if (isect.test(0) == true && isect.test(1) == false) {
                c4_p = sm::geometry::crossing_point (l_c_1, l_c_2, l_n_1, l_n_2);
            } else if (isect.test(0) == true && isect.test(1) == true) {
                c4_p = e_p.less_one_dim() + (c_ortho * hw);
            } else { // no intersection, prev could have been end
                c4_p = e_p.less_one_dim() + (c_ortho * hw);
            }

            // o for 'other side'. Could re-use vars in future version. Or just subtract (*_ortho * w) from each.
            sm::vec<float, 2> o_l_p_1 = p_p.less_one_dim() - (p_ortho * hw) - p_vec; // makes it 3 times as long as the line.
            sm::vec<float, 2> o_l_p_2 = /*s_p.less_one_dim()*/ - (p_ortho * hw) + p_vec;
            sm::vec<float, 2> o_l_c_1 = /*s_p.less_one_dim()*/ - (c_ortho * hw) - c_vec;
            sm::vec<float, 2> o_l_c_2 = e_p.less_one_dim() - (c_ortho * hw) + c_vec;
            sm::vec<float, 2> o_l_n_1 = e_p.less_one_dim() - (n_ortho * hw) - n_vec;
            sm::vec<float, 2> o_l_n_2 = n_p.less_one_dim() - (n_ortho * hw) + n_vec;

            isect = sm::geometry::segments_intersect<float> (o_l_p_1, o_l_p_2, o_l_c_1, o_l_c_2);
            if (isect.test(0) == true && isect.test(1) == false) { // test for intersection but not colinear
                c2_p = sm::geometry::crossing_point (o_l_p_1, o_l_p_2, o_l_c_1, o_l_c_2);
            } else if (isect.test(0) == true && isect.test(1) == true) {
                c2_p = /*s_p.less_one_dim()*/ - (c_ortho * hw);
            } else { // no intersection. prev could have been start
                c2_p = /*s_p.less_one_dim()*/ - (c_ortho * hw);
            }

            isect = sm::geometry::segments_intersect<float> (o_l_c_1, o_l_c_2, o_l_n_1, o_l_n_2);
            if (isect.test(0) == true && isect.test(1) == false) {
                c3_p = sm::geometry::crossing_point (o_l_c_1, o_l_c_2, o_l_n_1, o_l_n_2);
            } else if (isect.test(0) == true && isect.test(1) == true) {
                c3_p = e_p.less_one_dim() - (c_ortho * hw);
            } else { // no intersection. next could have been end
                c3_p = e_p.less_one_dim() - (c_ortho * hw);
            }

            // Transform and rotate back into c1-c4
            sm::quaternion<float> rotn_inv = rotn.invert();
            c1 = rotn_inv * c1_p.plus_one_dim() + start;
            c2 = rotn_inv * c2_p.plus_one_dim() + start;
            c3 = rotn_inv * c3_p.plus_one_dim() + start;
            c4 = rotn_inv * c4_p.plus_one_dim() + start;

            // Now create the vertices from these four corners, c1-c4
            this->vertex_push (c1, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c2, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c3, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->vertex_push (c4, this->vertexPositions);
            this->vertex_push (_uz, this->vertexNormals);
            this->vertex_push_colour (col, this->vertexColors);

            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+1);
            this->indices.push_back (this->idx+2);

            this->indices.push_back (this->idx);
            this->indices.push_back (this->idx+2);
            this->indices.push_back (this->idx+3);

            // Update idx
            this->idx += 4;
        } // end computeFlatLine that joins perfectly

        //! Make a joined up line with previous.
        void computeFlatLineP (sm::vec<float> start, sm::vec<float> end,
                               sm::vec<float> prev,
                               sm::vec<float> _uz,
                               std::array<float, 3> col,
                               float w = 0.1f)
        {
            this->computeFlatLine (start, end, prev, end, _uz, col, w);
        } // end computeFlatLine that joins perfectly with prev

        //! Flat line, joining up with next
        void computeFlatLineN (sm::vec<float> start, sm::vec<float> end,
                               sm::vec<float> next,
                               sm::vec<float> _uz,
                               std::array<float, 3> col,
                               float w = 0.1f)
        {
            this->computeFlatLine (start, end, start, next, _uz, col, w);
        }

        // Like computeLine, but this line has no thickness and it's dashed.
        // dashlen: the length of dashes
        // gap prop: The proportion of dash length used for the gap
        void computeFlatDashedLine (sm::vec<float> start, sm::vec<float> end,
                                    sm::vec<float> _uz,
                                    std::array<float, 3> col,
                                    float w = 0.1f, float shorten = 0.0f,
                                    float dashlen = 0.1f, float gapprop = 0.3f)
        {
            if (dashlen == 0.0f) { return; }

            // The vector from start to end defines direction of the line
            sm::vec<float> vstart = start;
            sm::vec<float> vend = end;

            sm::vec<float> v = vend - vstart;
            float linelen = v.length();
            v.renormalize();

            // If shorten is not 0, then modify vstart and vend
            if (shorten > 0.0f) {
                vstart = start + v * shorten;
                vend = end - v * shorten;
                linelen = v.length() - shorten * 2.0f;
            }

            // vv is normal to v and _uz
            sm::vec<float> vv = v.cross(_uz);
            vv.renormalize();

            // Loop, creating the dashes
            sm::vec<float> dash_s = vstart;
            sm::vec<float> dash_e = dash_s + v * dashlen;
            sm::vec<float> dashes = dash_e - vstart;

            while (dashes.length() < linelen) {

                // corners of the line, and the start angle is determined from vv and w
                sm::vec<float> ww = vv * w * 0.5f;
                sm::vec<float> c1 = dash_s + ww;
                sm::vec<float> c2 = dash_s - ww;
                sm::vec<float> c3 = dash_e - ww;
                sm::vec<float> c4 = dash_e + ww;

                this->vertex_push (c1, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);

                this->vertex_push (c2, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);

                this->vertex_push (c3, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);

                this->vertex_push (c4, this->vertexPositions);
                this->vertex_push (_uz, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);

                // Number of vertices = segments * 4 + 2.
                std::int32_t nverts = 4;

                // After creating vertices, push all the indices.
                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+1);
                this->indices.push_back (this->idx+2);

                this->indices.push_back (this->idx);
                this->indices.push_back (this->idx+2);
                this->indices.push_back (this->idx+3);

                // Update idx
                this->idx += nverts;

                // Next dash
                dash_s = dash_e + v * dashlen * gapprop;
                dash_e = dash_s + v * dashlen;
                dashes = dash_e - vstart;
            }

        } // end computeFlatDashedLine

        // Compute a flat line circle outline
        void computeFlatCircleLine (sm::vec<float> centre, sm::vec<float> norm, sm::vec<float> inplane, float radius,
                                    float linewidth, std::array<float, 3> col, std::int32_t segments = 128)
        {
            inplane.renormalize();
            sm::vec<float> norm_x_inplane = norm.cross(inplane);

            float half_lw = linewidth / 2.0f;
            float r_in = radius - half_lw;
            float r_out = radius + half_lw;
            // Inner ring at radius radius-linewidth/2 with normals in direction norm;
            // Outer ring at radius radius+linewidth/2 with normals also in direction norm
            for (std::int32_t j = 0; j < segments; j++) {
                float t = j * sm::mathconst<float>::two_pi / static_cast<float>(segments);
                sm::vec<float> c_in = inplane * std::sin(t) * r_in + norm_x_inplane * std::cos(t) * r_in;
                this->vertex_push (centre+c_in, this->vertexPositions);
                this->vertex_push (norm, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
                sm::vec<float> c_out = inplane * std::sin(t) * r_out + norm_x_inplane * std::cos(t) * r_out;
                this->vertex_push (centre+c_out, this->vertexPositions);
                this->vertex_push (norm, this->vertexNormals);
                this->vertex_push_colour (col, this->vertexColors);
            }
            // Added 2*segments vertices to vertexPositions

            // After creating vertices, push all the indices.
            for (std::int32_t j = 0; j < segments; j++) {
                std::int32_t jn = (segments + ((j+1) % segments)) % segments;
                this->indices.push_back (this->idx+(2*j));
                this->indices.push_back (this->idx+(2*jn));
                this->indices.push_back (this->idx+(2*jn+1));
                this->indices.push_back (this->idx+(2*j));
                this->indices.push_back (this->idx+(2*jn+1));
                this->indices.push_back (this->idx+(2*j+1));
            }
            this->idx += 2 * segments; // nverts

        } // end computeFlatCircleLine

        // Compute a flat line circle outline
        void computeFlatCircleLine (sm::vec<float> centre, sm::vec<float> norm, float radius,
                                    float linewidth, std::array<float, 3> col, std::int32_t segments = 128)
        {
            // circle in a plane defined by a point (v0 = vstart or vend) and a normal
            // (v) can be found: Choose random vector vr. A vector inplane = vr ^ v. The
            // unit in-plane vector is inplane.normalise. Can now use that vector in the
            // plan to define a point on the circle. Note that this starting point on
            // the circle is at a random position, which means that this version of
            // computeFlatCircleLine is useful for tubes that have quite a few segments.
            sm::vec<float> rand_vec;
            rand_vec.randomize();
            sm::vec<float> inplane = rand_vec.cross(norm);
            // Sub call to the method that takes a normal vector AND an inplane vector:
            this->computeFlatCircleLine (centre, norm, inplane, radius, linewidth, col, segments);
        }

        // Compute triangles to form a true cuboid from 8 corners.
        void computeCuboid (const std::array<sm::vec<float>, 8>& v, const std::array<float, 3>& clr)
        {
            this->computeFlatQuad (v[0], v[1], v[2], v[3], clr);
            this->computeFlatQuad (v[0], v[4], v[5], v[1], clr);
            this->computeFlatQuad (v[1], v[5], v[6], v[2], clr);
            this->computeFlatQuad (v[2], v[6], v[7], v[3], clr);
            this->computeFlatQuad (v[3], v[7], v[4], v[0], clr);
            this->computeFlatQuad (v[7], v[6], v[5], v[4], clr);
        }

        // Compute a rhombus using the four defining coordinates. The coordinates are named as if
        // they were the origin, x, y and z of a right-handed 3D coordinate system. These define three edges
        void computeRhombus (const sm::vec<float>& o, const sm::vec<float>& x, const sm::vec<float>& y, const sm::vec<float>& z,
                             const std::array<float, 3>& clr)
        {
            // Edge vectors
            sm::vec<float> edge1 = x - o;
            sm::vec<float> edge2 = y - o;
            sm::vec<float> edge3 = z - o;

            // Compute the face normals
            sm::vec<float> _n1 = edge1.cross (edge2);
            _n1.renormalize();
            sm::vec<float> _n2 = edge2.cross (edge3);
            _n2.renormalize();
            sm::vec<float> _n3 = edge1.cross (edge3);
            _n3.renormalize();

            // Push positions and normals for 24 vertices to make up the rhombohedron; 4 for each face.
            // Front face
            this->vertex_push (o,                        this->vertexPositions);
            this->vertex_push (o + edge1,                this->vertexPositions);
            this->vertex_push (o + edge3,                this->vertexPositions);
            this->vertex_push (o + edge1 + edge3,        this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (_n3, this->vertexNormals); }
            // Top face
            this->vertex_push (o + edge3,                 this->vertexPositions);
            this->vertex_push (o + edge1 + edge3,         this->vertexPositions);
            this->vertex_push (o + edge2 + edge3,         this->vertexPositions);
            this->vertex_push (o + edge2 + edge1 + edge3, this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (_n1, this->vertexNormals); }
            // Back face
            this->vertex_push (o + edge2 + edge3,         this->vertexPositions);
            this->vertex_push (o + edge2 + edge1 + edge3, this->vertexPositions);
            this->vertex_push (o + edge2,                 this->vertexPositions);
            this->vertex_push (o + edge2 + edge1,         this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (-_n3, this->vertexNormals); }
            // Bottom face
            this->vertex_push (o + edge2,                 this->vertexPositions);
            this->vertex_push (o + edge2 + edge1,         this->vertexPositions);
            this->vertex_push (o,                         this->vertexPositions);
            this->vertex_push (o + edge1,                 this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (-_n1, this->vertexNormals); }
            // Left face
            this->vertex_push (o + edge2,                 this->vertexPositions);
            this->vertex_push (o,                         this->vertexPositions);
            this->vertex_push (o + edge2 + edge3,         this->vertexPositions);
            this->vertex_push (o + edge3,                 this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (-_n2, this->vertexNormals); }
            // Right face
            this->vertex_push (o + edge1,                 this->vertexPositions);
            this->vertex_push (o + edge1 + edge2,         this->vertexPositions);
            this->vertex_push (o + edge1 + edge3,         this->vertexPositions);
            this->vertex_push (o + edge1 + edge2 + edge3, this->vertexPositions);
            for (std::uint16_t i = 0U; i < 4U; ++i) { this->vertex_push (_n2, this->vertexNormals); }

            // Vertex colours are all the same
            for (std::uint16_t i = 0U; i < 24U; ++i) { this->vertex_push_colour (clr, this->vertexColors); }

            // Indices for 6 faces
            for (std::uint16_t i = 0U; i < 6U; ++i) {
                this->indices.push_back (this->idx++);
                this->indices.push_back (this->idx++);
                this->indices.push_back (this->idx--);
                this->indices.push_back (this->idx++);
                this->indices.push_back (this->idx++);
                this->indices.push_back (this->idx++);
            }
        } // computeCuboid

        // Compute a rectangular cuboid of width (in x), height (in y) and depth (in z).
        void computeRectCuboid (const sm::vec<float>& o, const float wx, const float hy, const float dz,
                                const std::array<float, 3>& clr)
        {
            sm::vec<float> px = o + sm::vec<float>{wx, 0, 0};
            sm::vec<float> py = o + sm::vec<float>{0, hy, 0};
            sm::vec<float> pz = o + sm::vec<float>{0, 0, dz};
            this->computeRhombus (o, px, py, pz, clr);
        }

        // Compute the bounding box frame
        void computeBoundingBox()
        {
            // Draw a frame of tubes from bb.min to bb.max
            const float& x0 = this->bb.min[0];
            const float& y0 = this->bb.min[1];
            const float& z0 = this->bb.min[2];

            const float& x1 = this->bb.max[0];
            const float& y1 = this->bb.max[1];
            const float& z1 = this->bb.max[2];

            const sm::vec<float>& c0 = this->bb.min;
            sm::vec<float> c1 = { x1, y0, z0 };
            sm::vec<float> c2 = { x1, y1, z0 };
            sm::vec<float> c3 = { x0, y1, z0 };

            sm::vec<float> c4 = { x0, y0, z1 };
            sm::vec<float> c5 = { x1, y0, z1 };
            const sm::vec<float>& c6 = this->bb.max;
            sm::vec<float> c7 = { x0, y1, z1 };

            constexpr std::int32_t segs = 4;
            constexpr float zrot = 0.0f;
            auto cl = this->colour_bb;

            // Frame tube radius
            float r = this->bb.span().length() / 500.0f;

            // Base
            this->computeTube (c0, c1, sm::vec<float>::uy(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c1, c2, -sm::vec<float>::ux(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c2, c3, -sm::vec<float>::uy(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c3, c0, sm::vec<float>::ux(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            // Top
            this->computeTube (c4, c5, sm::vec<float>::uy(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c5, c6, -sm::vec<float>::ux(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c6, c7, -sm::vec<float>::uy(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            this->computeTube (c7, c4, sm::vec<float>::ux(), sm::vec<float>::uz(), cl, cl, r, segs, zrot, true);
            // Sides
            this->computeTube (c0, c4, sm::vec<float>::uy(), -sm::vec<float>::ux(), cl, cl, r, segs, zrot, true);
            this->computeTube (c1, c5, sm::vec<float>::uy(), -sm::vec<float>::ux(), cl, cl, r, segs, zrot, true);
            this->computeTube (c2, c6, sm::vec<float>::uy(), -sm::vec<float>::ux(), cl, cl, r, segs, zrot, true);
            this->computeTube (c3, c7, sm::vec<float>::uy(), -sm::vec<float>::ux(), cl, cl, r, segs, zrot, true);

            // Oriented bounding box local axes/half-extents may be useful when debugging
            constexpr bool show_obb_vectors = false;
            if constexpr (show_obb_vectors) {
                const sm::vec<float> obb_centre = this->bb.mid();
                this->computeTube (obb_centre, obb_centre + this->bb_x, sm::vec<float>::uy(), sm::vec<float>::uz(),
                                   cl, mplot::colour::crimson, r, segs, zrot, true);
                this->computeTube (obb_centre, obb_centre + this->bb_y, sm::vec<float>::uz(), sm::vec<float>::ux(),
                                   cl, mplot::colour::springgreen2, r, segs, zrot, true);
                this->computeTube (obb_centre, obb_centre + this->bb_z, sm::vec<float>::ux(), sm::vec<float>::uy(),
                                   cl, mplot::colour::blue2, r, segs, zrot, true);
            }
        }
    };

} // namespace mplot
