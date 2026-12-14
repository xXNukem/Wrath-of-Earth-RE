#include "app/video_settings.h"

#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace woe {
bool VideoSettings::valid() const {
    return scale>=0 && scale<=limit && aspect>=0 && aspect<=3 &&
           (!fov || (fov>=60 && fov<=120 && fov%5==0)) && !(automatic && gpu);
}

bool VideoSettings::operator==(const VideoSettings& other) const {
    return std::tie(scale,aspect,fov,fullscreen,gpu,automatic,vsync,helmetFrame)==
           std::tie(other.scale,other.aspect,other.fov,other.fullscreen,other.gpu,
                    other.automatic,other.vsync,other.helmetFrame);
}

double VideoSettings::ratio(vortex::DisplayExtent desktop) const {
    if (aspect==1) return 16./9;
    if (aspect==2) return 21./9;
    if (aspect==3 && desktop.valid()) return std::clamp(double(desktop.width)/desktop.height,4./3,4.);
    return 4./3;
}

std::vector<int> VideoSettings::modes(vortex::DisplayExtent desktop,vortex::DisplayExtent maximum) const {
    std::vector<int> result{1};
    canvas.modes(maximum,ratio(desktop),limit,[&](auto extent,bool native) {
        result.push_back(native ? 0 : extent.height/canvas.rows);
    });
    return result;
}

Viewport VideoSettings::projection(vortex::DisplayExtent desktop,vortex::DisplayExtent maximum) const {
    if (!valid() || !maximum.valid()) throw std::invalid_argument("Invalid video preferences");
    const auto selected=ratio(desktop);
    const auto size=canvas.project(selected,std::max(scale,1),scale ? vortex::DisplayExtent{} : maximum);
    // Keep an even number of ray columns. Fractional MAX uses a two-sample
    // grid, independent of the 320x240 overlay and the desktop point size.
    const int zoom=scale ? scale : (size.height%240==0 ? size.height/240 : size.height<480 ? 1 : 2);
    const int unit=2*zoom;
    const int width=scale ? ((size.width+zoom)/unit)*unit : size.width/unit*unit;
    const int height=size.height-size.height%zoom;
    if (helmetFrame && !fov && width==320*zoom && height==240*zoom && zoom<=Viewport::max_scale)
        return Viewport(zoom);
    return Viewport::expanded(width,height,zoom,fov,helmetFrame);
}
}
