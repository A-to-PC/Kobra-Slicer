#ifndef slic3r_Brim_hpp_
#define slic3r_Brim_hpp_

#include "ExPolygon.hpp"
#include "Point.hpp"

#include<map>
#include<vector>

namespace Slic3r {

class Print;
class ExtrusionEntityCollection;
class PrintTryCancel;
class ObjectID;

// Produce brim lines around those objects, that have the brim enabled.
// Collect islands_area to be merged into the final 1st layer convex hull.
void make_brim(const Print& print, PrintTryCancel try_cancel,
    Polygons& islands_area, std::map<ObjectID, ExtrusionEntityCollection>& brimMap,
    std::map<ObjectID, ExtrusionEntityCollection>& supportBrimMap,
    std::vector<std::pair<ObjectID, unsigned int>>& objPrintVec,
    std::vector<unsigned int>& printExtruders,
    std::map<ObjectID, ExPolygons>* objectBrimAreasOut = nullptr,
    std::map<ObjectID, ExPolygons>* supportBrimAreasOut = nullptr);

ExtrusionEntityCollection makeBrimInfill(const ExPolygons& singleBrimArea, const Print& print, const Polygons& islands_area);
ExtrusionEntityCollection makeBrimInfillFromPlateCoordinates(const ExPolygons& singleBrimArea, const Print& print, const Polygons& islands_area);

// Kobra Slicer: Auto brim width (mm) for a part of the given height (mm) standing on a contact of
// the given radius (mm, the disc-equivalent of the first layer along its weakest axis).
double auto_brim_width_from_contact(double contact_radius, double height, double adhesion);
// The same for a first layer footprint (scaled ExPolygons). Arrange uses it to know how far each
// part's Auto brim will reach before anything is sliced.
double auto_brim_width_for_footprint(const ExPolygons &footprint, double height, double adhesion);

// BBS: automatically make brim
ExtrusionEntityCollection make_brim_auto(const Print &print, PrintTryCancel try_cancel, Polygons &islands_area);

} // Slic3r

#endif // slic3r_Brim_hpp_
