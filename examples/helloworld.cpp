#ifdef MPLOT_COMPILE_CORE_AS_MODULES
import mplot.visual;
#else
#include <mplot/Visual.hpp>
#endif

int main()
{
    mplot::Visual<mplot::gl::version_4_1> v(600, 400, "Hello World!");
    v.addLabel ("Hello World!", {0,0,0});
    v.keepOpen();
    return 0;
}
