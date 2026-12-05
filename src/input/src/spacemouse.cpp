#include "resinforge/input/spacemouse.hpp"

#include "nullspacemouse.hpp"
#ifdef RESINFORGE_HAVE_SPNAV
#include "spnavspacemouse.hpp"
#endif

namespace resinforge::input {

std::unique_ptr<SpaceMouseSource> SpaceMouseSource::create(QObject* parent)
{
#ifdef RESINFORGE_HAVE_SPNAV
    return std::make_unique<SpnavSpaceMouse>(parent);
#else
    return std::make_unique<NullSpaceMouse>(parent);
#endif
}

} // namespace resinforge::input
