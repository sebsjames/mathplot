// Add some text as a VisualModel
module;

#include <cstdint>
#include <string>
#include <iostream>
#include <vector>
#include <array>
#include <stdexcept>

#ifndef MPLOT_COMPILE_CORE_AS_MODULES
# include <mplot/VisualModel.hpp>
#endif

export module mplot.txtvisual;

#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visualmodel;
#endif
import sm.vec;
import mplot.tools;
export import mplot.textfeatures;

export namespace mplot
{
    template<std::int32_t glver = mplot::gl::version_4_1>
    class TxtVisual : public VisualModel<glver>
    {
    public:
        TxtVisual (const std::string& _text,
                   const sm::vec<float, 3>& _offset,
                   const mplot::TextFeatures& _tf)
        {
            this->viewmatrix.translate (_offset);
            this->text = _text;
            this->tf = _tf;
        }

        void initializeVertices()
        {
            // No op, but add text
            this->addLabel (this->text, sm::vec<float>{}, this->tf);
        }

        void update (const std::string& newtext)
        {
            this->text = newtext;
            this->reinit_with_clearTexts();
        }

        std::string text;
        mplot::TextFeatures tf;
    };
}
