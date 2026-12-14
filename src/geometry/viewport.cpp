#include "geometry/viewport.h"

#include <vortex/render/first_person/raycast/tabulated_projection.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

namespace woe {
Viewport Viewport::expanded(int width,int height,int scale,int fov,bool frame) {
    if (scale<1 || scale>24 || width<320*scale || height<240*scale ||
        height>5760 || width>23040 || width%(2*scale) || height%scale ||
        (fov && (fov<60 || fov>120)))
        throw std::invalid_argument("Unsupported scene dimensions");
    Viewport view;
    view.scale=scale;
    view.columns=width/scale;
    view.canvasRows=height/scale;
    view.helmetFrame=frame;
    // The reticle is at (160,89), not the centre of H4. Keep a symmetric
    // ray grid around that point, then crop only the surplus top rows.
    const double units=double(view.canvasRows)/240;
    const int half=view.canvasRows-int(std::lround(89*units));
    view.rows=2*half;
    view.focal=fov ? vortex::first_person::perspectiveFocal(int(std::lround(scene_width*units)),fov)
                   : int(std::lround(scene_focal_pixels*units));
    const double ratio=double(scene_focal_pixels)/view.focal;
    view.numerator=int(std::lround(scene_size_numerator/ratio));
    auto tables=std::make_shared<ViewTables>();
    tables->offsets=vortex::first_person::perspectiveOffsets(view.columns,view.focal,1024);
    // 512 panorama texels cover 4096 headings. Extend by the actual ray
    // angle on each axis. A linear extrapolation can pass the pole and
    // repeat the first PCX row across much of a wide-angle sky.
    for (const int offset:tables->offsets)
        tables->skyColumns.push_back(64-int(std::ceil(offset/8.)));
    const auto elevation=vortex::first_person::perspectiveOffsets(view.rows,view.focal,1024);
    for (int r=0;r<half;++r) {
        tables->distances.push_back(view.numerator/(r+1));
        tables->skyRows.push_back(std::max(3,81-elevation[r+1]/8));
    }
    view.tables=tables;
    return view;
}
}
