#pragma once
#include "format_registry.hpp"
#include <bitset>
#include <optional>

namespace cpv::install {
// Indices only live in memory. Persist the selected names in the existing
// owned FileAssociations records, so registry order cannot change a repair.
using AssociationSet = std::bitset<registered_formats.size()>;
inline AssociationSet all_associations() {
    AssociationSet result;
    result.set();
    return result;
}
inline AssociationSet resolve_associations(bool enabled, bool explicit_choice,
        const std::optional<AssociationSet>& requested,
        const std::optional<AssociationSet>& previous) {
    if (requested) return *requested;
    if (!explicit_choice && previous) return *previous;
    return enabled ? all_associations() : AssociationSet{};
}
}
