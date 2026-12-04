export module v;
export template <typename S>
struct vv
{
    enum class wrapdata { none, wrap };
    S x{};
    template <wrapdata w = wrapdata::none>
    S f () const { return w == wrapdata::none ? x : S{}; }
};
