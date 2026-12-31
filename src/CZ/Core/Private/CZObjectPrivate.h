#ifndef CZ_CZOBJECTPRIVATE_H
#define CZ_CZOBJECTPRIVATE_H

#include <CZ/Core/CZObject.h>
#include <list>
#include <unordered_map>

class CZ::CZObject::ObjectImp
{
public:
    // Monitors of this object, the last installed first
    std::list<CZObject*> installedEventFilters;

    // Objects this one monitors, and its position in their installedEventFilters
    std::unordered_map<CZObject*, std::list<CZObject*>::iterator> eventFilterSubscriptions;
};

#endif // CZ_CZOBJECTPRIVATE_H
