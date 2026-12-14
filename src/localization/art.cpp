#include "localization/art.h"

#include "localization/catalog.h"
#include "localization/font.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"

#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/pixel_canvas.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace woe::localization {
namespace {
struct Legend {
    unsigned row;
    std::string_view text;
};

constexpr Legend finale[]{
    {0,"Comandante Kreigson,"}, {19,"su misión ha sido"}, {38,"un éxito rotundo."},
    {107,"¿Quién habría imaginado"}, {126,"que la reina daba vida"},
    {145,"a todos los alienígenas"}, {164,"de este sector?"},
    {233,"El estudio de las ruinas"}, {252,"demuestra que este"},
    {271,"no es el planeta natal"}, {290,"de los alienígenas."},
    {399,"Habrá que estar alerta"}, {418,"la próxima vez que veamos"}, {437,"a estas criaturas..."}
};

constexpr Legend roles[]{
    {141,"Programación"}, {297,"Arte"}, {649,"Edición"}, {805,"Programación auxiliar"},
    {961,"Música y efectos"}, {1154,"Guion gráfico"}, {1310,"Animación"},
    {1466,"Diseño de niveles"}, {1732,"Agradecimientos especiales"}
};
}

ScrollRows scroll(RscArchive& archive, bool credits) {
    // Replace just the lettering on the original scanlines. The strip still
    // consumes every record, including blank lines, in its original order.
    const auto setup = archive.read("N_SETUP.DRV",0,0x442d);
    if (setup.size() != 0x442d) throw std::runtime_error("Missing scroll font");
    std::array<std::uint8_t,256> ink{};
    constexpr std::uint8_t gradient[]{101,99,97,96,94,93,91,89,87};
    for (unsigned i=0; i<9; ++i) ink[128+i] = gradient[i];
    ScrollRows rows;
    auto compose = [&](Legend label) {
        const auto run = menu_run(setup,label.text);
        const auto top = label.row ? label.row-3 : 0;
        const int height = credits ? 16 : 12;
        std::vector<std::uint8_t> pixels(320*height,255);
        const vortex::TextCanvas<std::uint8_t> target{pixels.data(),320,height,320,nullptr,0,ink.data()};
        if (run.width()>316) throw std::logic_error("Scroll label too wide");
        target.draw(run,{run.centered(320),credits ? 5 : 3,12});
        for (int i=0; i<height; ++i) {
            const auto begin = pixels.begin()+320*i;
            rows.emplace(top+i,std::vector<std::uint8_t>(begin,begin+320));
        }
    };
    if (credits) {
        for (auto line : roles) compose(line);
    } else {
        for (auto line : finale) compose(line);
    }
    return rows;
}

void security_card(const HudResources& hud, vortex::IndexedCanvas canvas, int x, int y) {
    if (hud.language != Language::spanish) return;
    // Piece 39 is shared by the four access cards. Retain the issuer,
    // the inset at the right and the level code after the original colon.
    canvas.fill(x+27,y+21,27,9,5);
    canvas.fill(x+55,y+21,1,4,1);
    canvas.fill(x+56,y+24,2,1,5);
    canvas.fill(x+34,y+31,19,3,6);
    std::array<std::uint8_t,256> ink{};
    ink.fill(11);
    const auto& box = canvas.box;
    const vortex::TextCanvas<std::uint8_t> target{
        canvas.pixels.data(),box.width,box.height,box.width,nullptr,0,ink.data()};
    static const auto pass = encode("Pase");
    static const auto level = encode("Nivel");
    target.draw(hud_run(hud,pass),{x+30-box.x,y+21-box.y,7});
    target.draw(hud_run(hud,level),{x+31-box.x,y+28-box.y,7});
}

void landing_display(const HudResources& hud, unsigned frame, std::vector<std::uint8_t>& page) {
    // A9 is delta coded. Paint only a presentation copy so translated letters
    // cannot leak into subsequent frames. Positions are one-based A9 frames.
    if (!frame || frame>44 || page.size()!=320*240) return;
    vortex::IndexedCanvas canvas({0,0,320,240},page);
    const auto replace = [&](int x,int y,int width,int left,std::string_view label,int paper,int color) {
        canvas.fill(x,y,width,5,std::uint8_t(paper));
        std::array<std::uint8_t,256> ink{};
        ink.fill(std::uint8_t(color));
        const auto codes = encode(label);
        const vortex::TextCanvas<std::uint8_t> target{page.data(),320,240,320,nullptr,0,ink.data()};
        target.draw(localization::hud_run(hud,codes),{left,y,7});
    };
    constexpr int shipY[]{20,20,20,20,20,22,24,26,28,31,34,37,40,44,48,52,56,60,64,68,72,76,80,84,88,92};
    if (frame<=37) {
        const int y = frame<=26 ? shipY[frame-1] : 94;
        replace(122,y,33,130,"Nave",page[320*y+121],page[320*y+122]);
    }
    struct Position { int x,y; };
    constexpr Position capsule[]{
        {163,75},{168,73},{174,72},{181,72},{188,73},{196,77},{203,80},{209,83},{215,87},
        {221,92},{227,98},{233,104},{238,110},{243,116},{247,121},{249,125},{251,129}
    };
    if (frame>=25 && frame<=41) {
        const auto p = capsule[frame-25];
        replace(p.x,p.y,12,p.x,"Cáp.",217,208);
    }
    if (frame>35) return;
    const auto paper = page[320*165+229];
    if (frame<8) replace(229,165,71,232,"Nave liberada",paper,208);
    else if (frame<22)
        replace(229,165,71,235,frame%2 ? "¡Misil en ruta!" : "¡Alerta!",paper,192);
    else if (frame<25) replace(229,165,71,232,"Soltar cápsula",paper,192);
    else replace(229,165,71,231,"Cápsula libre",paper,page[320*165+241]);
}
}
