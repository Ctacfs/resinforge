#include "resintinker/input/spacemouse.hpp"

#include "nullspacemouse.hpp"
#ifdef RESINTINKER_HAVE_SPNAV
#include "spnavspacemouse.hpp"
#endif

namespace resintinker::input {

std::unique_ptr<SpaceMouseSource> SpaceMouseSource::create(QObject* parent)
{
#ifdef RESINTINKER_HAVE_SPNAV
    return std::make_unique<SpnavSpaceMouse>(parent);
#else
    return std::make_unique<NullSpaceMouse>(parent);
#endif
}

} // namespace resintinker::input
