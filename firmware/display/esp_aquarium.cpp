#include "esp_aquarium.hpp"
#include "esp_art.hpp"
#include "habitat_art.hpp"
#ifdef CYBERFISH_PRISM_TOUR
#include "prism_tour.hpp"
#endif
#ifdef CYBERFISH_PRISM_CANDIDATE
#include "prism_palette.hpp"
#endif

#include <algorithm>
#include <array>
#include <cmath>

namespace cyberfish::esp {
namespace {
struct Sprite {
    const std::uint16_t* color;
    const std::uint8_t* alpha;
    int width;
    int height;
};
constexpr std::array sprites{
    Sprite{art::tetra, art::tetraAlpha, 34, 12},
    Sprite{art::clownfish, art::clownfishAlpha, 36, 17},
    Sprite{art::guppy, art::guppyAlpha, 36, 15}
};
static_assert(sizeof(art::background) == 240 * 240 * 2);
static_assert(sizeof(art::tetraAlpha) * 2 == 34 * 12);
static_assert(sizeof(art::clownfishAlpha) * 2 == 36 * 17);
static_assert(sizeof(art::guppyAlpha) * 2 == 36 * 15);
constexpr int habitatFrames = 6;
constexpr std::array habitatSprites{
    Sprite{habitatArt::blueDreamColor,habitatArt::blueDreamAlpha,habitatArt::blueDreamWidth,habitatArt::blueDreamHeight},
    Sprite{habitatArt::riverSnailColor,habitatArt::riverSnailAlpha,habitatArt::riverSnailWidth,habitatArt::riverSnailHeight},
    Sprite{habitatArt::moonColor,habitatArt::moonAlpha,habitatArt::moonWidth,habitatArt::moonHeight}
};
static_assert(sizeof(habitatArt::blueDreamColor) == habitatFrames*habitatArt::blueDreamWidth*habitatArt::blueDreamHeight*2);
static_assert(sizeof(habitatArt::blueDreamAlpha)*4 == sizeof(habitatArt::blueDreamColor));
static_assert(sizeof(habitatArt::riverSnailColor) == habitatFrames*habitatArt::riverSnailWidth*habitatArt::riverSnailHeight*2);
static_assert(sizeof(habitatArt::riverSnailAlpha)*4 == sizeof(habitatArt::riverSnailColor));
static_assert(sizeof(habitatArt::moonColor) == habitatFrames*habitatArt::moonWidth*habitatArt::moonHeight*2);
static_assert(sizeof(habitatArt::moonAlpha)*4 == sizeof(habitatArt::moonColor));
static_assert(width % habitatArt::oceanWidth == 0 && height % habitatArt::oceanHeight == 0);
constexpr std::uint16_t rgb(unsigned r, unsigned g, unsigned b) {
    return static_cast<std::uint16_t>(((r & 248U) << 8U) | ((g & 252U) << 3U) | (b >> 3U));
}

std::uint16_t blend(std::uint16_t dest, std::uint16_t source, unsigned alpha) {
    if (alpha == 15) return source;
    const unsigned back = 15 - alpha;
    const unsigned red = (((dest >> 11) * back + (source >> 11) * alpha) + 7) / 15;
    const unsigned green = ((((dest >> 5) & 63) * back + ((source >> 5) & 63) * alpha) + 7) / 15;
    const unsigned blue = (((dest & 31) * back + (source & 31) * alpha) + 7) / 15;
    return static_cast<std::uint16_t>((red << 11) | (green << 5) | blue);
}

struct Band {
    ArrayView<std::uint16_t> buffer;
    int top;
    int bottom;
    void pixel(int x, int y, std::uint16_t color, unsigned alpha = 15) const {
        if (x < 0 || x >= width || y < top || y >= bottom || alpha == 0) return;
        auto& dest = buffer[(y-top)*width+x];
        dest = blend(dest,color,alpha);
    }
};

// Tables keep color adjustments out of the per-pixel floating-point path.
struct Tone {
    std::array<std::uint16_t, 32> red, blue;
    std::array<std::uint16_t, 64> green;
    explicit Tone(const EnvironmentLight& light) {
        const auto scale = [base = .39F + .61F * light.ambient](float tint) {
            return static_cast<unsigned>(256.0F * base * (.63F + .37F * tint) + .5F);
        };
        const unsigned r = scale(light.red), g = scale(light.green), b = scale(light.blue);
        for (unsigned i = 0; i < 32; ++i) {
            red[i] = static_cast<std::uint16_t>(std::min(31U, (i * r + 128) >> 8) << 11);
            blue[i] = static_cast<std::uint16_t>(std::min(31U, (i * b + 128) >> 8));
        }
        for (unsigned i = 0; i < 64; ++i)
            green[i] = static_cast<std::uint16_t>(std::min(63U, (i * g + 128) >> 8) << 5);
    }
    [[nodiscard]] std::uint16_t apply(std::uint16_t pixel) const {
        return red[pixel >> 11] | green[(pixel >> 5) & 63] | blue[pixel & 31];
    }
};

float depth(std::uint32_t id) {
    return static_cast<float>((id * 37U) % 101U) * 0.01F;
}

void drawFish(const Band& band, const Fish& fish, float time
#ifdef CYBERFISH_PRISM_MOTION
              ,const SwimPose* pose
#endif
              ) {
    const auto& sprite = sprites[static_cast<std::size_t>(fish.species)];
#ifdef CYBERFISH_PRISM_CANDIDATE
    float scale = prism::fishScale(depth(fish.id));
#ifdef CYBERFISH_LIVING_DEMO
    if(pose) scale*=.52f+.38f*pose->growth;
#endif
#else
    const float scale = 0.80F + depth(fish.id) * 0.27F;
#endif
    const float halfWidth = sprite.width * scale * 0.5F;
    const float halfHeight = sprite.height * scale * 0.5F;
#ifdef CYBERFISH_PRISM_MOTION
    // The conservative radius contains every rotated corner and the full bend.
    const float bentHeight=halfHeight+7.F;
    const int radius=static_cast<int>(std::ceil(std::sqrt(halfWidth*halfWidth+bentHeight*bentHeight)))+1;
#else
    const int radius = static_cast<int>(std::ceil(halfWidth + 3.0F));
#endif
    const float centerX = std::clamp(fish.position.x, static_cast<float>(radius), width - 1.0F - radius);
    const float centerY = std::clamp(fish.position.y, static_cast<float>(radius), height - 1.0F - radius);
    const int firstY = std::max(band.top, static_cast<int>(centerY) - radius);
    const int lastY = std::min(band.bottom, static_cast<int>(centerY) + radius + 1);
    if (firstY >= lastY) return;
    const float speed = fish.velocity.length();
    Vec2 heading = speed > 0.01F ? fish.velocity / speed : Vec2{1,0};
#ifdef CYBERFISH_PRISM_MOTION
    if (pose) heading=pose->heading;
#endif
    const float facing = heading.x < 0 ? -1.0F : 1.0F;
    const float phase = time * (9.5F + speed * 0.20F) + fish.id * 2.39996F;
#ifdef CYBERFISH_PRISM_MOTION
    const float swimPhase=pose ? 6.2831853F*(pose->phase+.139F*(fish.id%7)) : phase;
    const float drive=1.8F+std::min(speed*.11F,2.8F);
    const float bodyWave=std::sin(swimPhase)*drive;
    const float tailWave=std::sin(swimPhase-1.35F)*drive;
    const float turnLag=pose ? pose->turn*facing*2.8F : 0.F;
#else
    const float tailWave = std::sin(phase) * (1.25F + speed * 0.028F);
#endif
#ifdef CYBERFISH_PRISM_MOTION
    // Project the conservative bent-sprite rectangle on the LCD axes.
    const float horizontal=std::abs(heading.x);
    const float vertical=std::abs(heading.y);
    const int extentX=static_cast<int>(std::ceil(horizontal*halfWidth+vertical*bentHeight))+1;
    const int extentY=static_cast<int>(std::ceil(vertical*halfWidth+horizontal*bentHeight))+1;
    const int firstX=std::max(0,static_cast<int>(centerX)-extentX);
    const int lastX=std::min(width,static_cast<int>(centerX)+extentX+1);
    const int startY=std::max(firstY,static_cast<int>(centerY)-extentY);
    const int endY=std::min(lastY,static_cast<int>(centerY)+extentY+1);
#else
    const int firstX = std::max(0, static_cast<int>(centerX) - radius);
    const int lastX = std::min(width, static_cast<int>(centerX) + radius + 1);
    const int startY=firstY, endY=lastY;
#endif
    for (int y = startY; y < endY; ++y) {
        const float dy = y - centerY;
        for (int x = firstX; x < lastX; ++x) {
            const float dx = x - centerX;
            const float localX = dx * heading.x + dy * heading.y;
            const float u = (localX + halfWidth) / scale;
            if (u < 0 || u >= sprite.width) continue;
            const float tail = (1.0F - u / sprite.width);
#ifdef CYBERFISH_PRISM_MOTION
            const float bend=tail*tail*(bodyWave+(tailWave-bodyWave)*tail+turnLag);
#else
            const float bend=tailWave*tail*tail;
#endif
            const float localY = facing * (-dx * heading.y + dy * heading.x) - bend;
            const float v = (localY + halfHeight) / scale;
            if (v < 0 || v >= sprite.height) continue;
            const int index = static_cast<int>(v)*sprite.width + static_cast<int>(u);
            const auto alpha = (sprite.alpha[index / 2] >> (4 * (index % 2))) & 15;
#ifdef CYBERFISH_PRISM_CANDIDATE
            band.pixel(x,y,sprite.color[index],prism::fishEdgeAlpha(alpha,sprite.color[index]));
#else
            band.pixel(x,y,sprite.color[index],alpha);
#endif
        }
    }
}

void drawHabitatAnimal(const Band& band, const HabitatAnimal& animal, const SimulationConfig& config,
                       const Tone& tone) {
    const auto& sprite = habitatSprites[static_cast<std::size_t>(animal.species)];
    const int w = std::max(1,static_cast<int>(animal.width*width+.5F));
    const int h = std::max(1,(w*sprite.height + sprite.width/2)/sprite.width);
    const int left = static_cast<int>(animal.position.x * width / config.width) - w/2;
    const int top = static_cast<int>(animal.position.y * height / config.height) - h/2;
    const int firstY = std::max(band.top,top);
    const int lastY = std::min(band.bottom,top+h);
    if (firstY >= lastY) return;
    const int frame = std::clamp(static_cast<int>(animal.animation*habitatFrames),0,habitatFrames-1);
    const int firstX = std::max(0,left), lastX = std::min(width,left+w);
    for (int y=firstY; y<lastY; ++y) {
        const int row = (frame*sprite.height+(y-top)*sprite.height/h)*sprite.width;
        for (int x=firstX; x<lastX; ++x) {
            const int column = (x-left)*sprite.width/w;
            const int index = row + (animal.facesRight ? sprite.width-1-column : column);
            const unsigned alpha = (sprite.alpha[index/2] >> (4*(index%2))) & 15;
            if (alpha != 0) band.pixel(x,y,tone.apply(sprite.color[index]),alpha);
        }
    }
}

void drawOcean(const Band& band, const SimulationWorld& world, const Tone& tone, float time) {
    constexpr int horizonStep = width / habitatArt::oceanWidth;
    constexpr int depthStep = height / habitatArt::oceanHeight;
    for (int y=band.top; y<band.bottom; ++y) {
        const int row = y/depthStep, lower = std::min(row+1,habitatArt::oceanHeight-1);
        const auto* above = habitatArt::ocean + row*habitatArt::oceanWidth;
        const auto* below = habitatArt::ocean + lower*habitatArt::oceanWidth;
        const int fraction = y%depthStep;
        const auto tint = [&](int column) {
            return (depthStep-fraction)*above[column]+fraction*below[column];
        };
        auto* dest = band.buffer.begin() + (y-band.top)*width;
        int left = tint(0);
        for (int column=0; column<habitatArt::oceanWidth; ++column) {
            const int right = tint(std::min(column+1,habitatArt::oceanWidth-1));
            for (int px=0; px<horizonStep; ++px) {
                const int x = column*horizonStep+px;
                const int light = ((horizonStep-px)*left+px*right)/(horizonStep*depthStep);
                const int phase = ((y&1)*2+(x&1))*256;
                dest[x] = tone.apply(habitatArt::oceanPalette[phase+light]);
            }
            left = right;
        }
    }
    if (!world.effects().silt) return;
    for (int i=0; i<36; ++i) {
        const int y = ((i*47+11) + static_cast<int>(time*(1.1F+.2F*(i%4)))) % height;
        if (y < band.top || y >= band.bottom) continue;
        const int x = ((i*79+49) + static_cast<int>(time*(2.1F+.23F*(i%5)))) % width;
        band.pixel(x,y,tone.apply(rgb(176,225,247)),3+(i%5));
    }
}

#ifdef CYBERFISH_PRISM_CANDIDATE
void paintPrismBackdrop(const Band& band,const Tone& tone) {
    const auto span=[&](int x0,int x1,int y,std::uint16_t color) {
        auto* row=band.buffer.begin()+(y-band.top)*width;
        std::fill(row+std::max(0,x0),row+std::min(width,x1),color);
    };
    struct Stone { int x,y,rx,ry; };
    constexpr std::array stones{
        Stone{8,194,22,11},Stone{228,202,23,13},Stone{30,217,19,12},
        Stone{214,225,29,14},Stone{11,235,19,11},Stone{192,228,12,7}
    };
    const auto back= tone.apply(rgb(5,19,28));
    const auto near= tone.apply(rgb(5,13,19));
    const auto sand= tone.apply(prism::floorAccent);
    const auto shelf= tone.apply(rgb(9,25,30));
    const auto stoneLight=tone.apply(rgb(13,35,40));
    const auto stoneShade=tone.apply(rgb(6,19,25));
    for(int y=band.top;y<band.bottom;++y) {
        span(0,width,y,tone.apply(prism::water(y)));
        // Offset side banks keep the center of the water column open.
        if(y>=160) {
            const int reach=(y-160)*(y-160)/84;
            span(0,reach+12,y,back);
            span(width-reach-9,width,y,back);
        }
        if(y>=203) {
            span(0,width,y,shelf);
            const int fall=(y-203)*(y-203)/39;
            span(81-fall,161+fall,y,sand);
        }
        for(const auto stone:stones) {
            const int dy=y-stone.y;
            if(dy<=-stone.ry || dy>=stone.ry) continue;
            const int inside=stone.ry*stone.ry-dy*dy;
            const int extent=stone.rx*inside/(stone.ry*stone.ry);
            span(stone.x-extent,stone.x+extent+1,y,dy<-1 ? stoneLight : stoneShade);
        }
        if(y>=223) {
            const int nearEdge=(y-220)*(y-220)/14;
            span(0,nearEdge+11,y,near);
            span(width-nearEdge-16,width,y,near);
        }
    }
}
#endif

#ifdef CYBERFISH_PRISM_MOTION
void drawPrismDepth(const Band& band,const SimulationWorld& world,const Tone& tone,float time) {
    struct Plant { int x,y,length,lean; bool near; };
    constexpr std::array plants{
        Plant{4,197,55,16,false}, Plant{28,214,32,12,false},
        Plant{230,199,57,-13,false}, Plant{211,217,35,-9,false},
        Plant{11,239,56,18,true}, Plant{37,239,35,10,true},
        Plant{228,239,67,-18,true}, Plant{198,239,34,-11,true}
    };
    for (auto plant:plants) {
        const int first=std::max(band.top,plant.y-plant.length);
        const int last=std::min(band.bottom,plant.y+1);
        if (first>=last) continue;
        const auto leaf=tone.apply(plant.near ? rgb(28,73,54) : rgb(23,56,52));
        const auto flow=world.flow().sample({static_cast<float>(plant.x),static_cast<float>(plant.y)});
        const float sway=std::sin(time*.86F+plant.x*.15F)*3.F+std::clamp(flow.x*.12F,-3.F,3.F);
        for (int y=first;y<last;++y) {
            const int rise=plant.y-y;
            const float t=static_cast<float>(rise)/plant.length;
            const int x=plant.x+static_cast<int>((plant.lean+sway)*t*t);
            band.pixel(x,y,leaf,plant.near ? 12 : 8);
            if (rise<plant.length-6 && rise%11>=6) {
                const int side=(rise/11)%2 ? 1 : -1;
                const int leafWidth=std::min(rise%11-5,11-rise%11);
                for(int n=1;n<=leafWidth+1;++n) band.pixel(x+side*n,y,leaf,plant.near ? 10 : 6);
            }
        }
    }
    const auto glint=tone.apply(rgb(109,153,142));
    for (int i=0;i<9;++i) {
        const int y=38+i*18;
        if (y<band.top || y>=band.bottom) continue;
        const int anchor=19+(i*83)%201;
        const auto flow=world.flow().sample({static_cast<float>(anchor),static_cast<float>(y)});
        const float drift=std::sin(time*.66F+i*1.7F);
        const int x=anchor+static_cast<int>(drift*(4.F+std::clamp(flow.x*.22F,-3.F,5.F)));
        band.pixel(x,y,glint,3);
    }
}
#endif

void drawReeds(const Band& band, const SimulationWorld& world, const Tone& tone, float time, bool foreground) {
    const float motion = world.effects().plantMotion ? 1.0F : 0.0F;
#ifdef CYBERFISH_PRISM_CANDIDATE
    const auto bladeColor = tone.apply(foreground ? rgb(24,54,42) : rgb(25,46,43));
    const auto shadeColor = tone.apply(foreground ? rgb(14,38,33) : rgb(18,32,32));
#else
    const auto bladeColor = tone.apply(rgb(105,143,49));
    const auto shadeColor = tone.apply(rgb(70,102,32));
#endif
    for (int cluster = 0; cluster < 3; ++cluster) {
        if ((cluster != 1) != foreground) continue;
        const int rootX = std::array{13, 222, 203}[cluster];
        const int rootY = std::array{238, 227, 239}[cluster];
        if (rootY < band.top || rootY - 40 >= band.bottom) continue;
        const float current = std::clamp(world.flow().sample({static_cast<float>(rootX),static_cast<float>(rootY)}).x,
                                         -35.0F, 35.0F);
        for (int blade = 0; blade < 5; blade += 2) {
            const int length = 18 + (blade*7 + cluster*3) % 24;
            const float sway = (blade-2)*2.8F + motion *
                (std::sin(time*1.08F + blade + cluster)*4.0F + current*0.19F);
            const int first = std::max(band.top,rootY-length+1);
            const int last = std::min(band.bottom,rootY+1);
            for (int y = first; y < last; ++y) {
                const float t = static_cast<float>(rootY-y)/length;
                const int x = rootX + blade - 2 + static_cast<int>(sway*t*t);
                band.pixel(x,y,bladeColor,9);
                if (t < 0.82F) band.pixel(x+1,y,shadeColor,8);
            }
        }
    }
}

[[maybe_unused]] void drawCaustics(const Band& band, const Tone& tone, float time, float intensity) {
    const auto surface = tone.apply(rgb(255,228,144));
    const auto bottom = tone.apply(rgb(254,220,131));
    for (int line = 0; line < 6; line += 2) {
        const int baseY = 2 + line*2;
        if (baseY+2 < band.top || baseY-2 >= band.bottom) continue;
        const float phase = time * 1.9F + line * 0.95F;
        for (int x = 0; x < 203; ++x) {
            const float wave = std::sin(x*0.135F+phase);
            if (wave > 0.79F) {
                const int y = baseY + static_cast<int>(2.2F * std::cos(x*0.050F+phase));
                band.pixel(x,y,surface,static_cast<unsigned>(intensity * (3.0F + wave*3.0F)));
            }
        }
    }
    for (int line = 0; line < 4; line += 2) {
        const int baseY = 205 + line*8;
        if (baseY+5 < band.top || baseY-5 >= band.bottom) continue;
        const int span = 27 + line*11;
        const float phase = time*1.04F + line*2.39F;
        for (int x = 120-span; x < 120+span; ++x) {
            const float luminance = std::sin(x*0.17F-phase);
            if (luminance < 0.26F) continue;
            const int y = baseY + static_cast<int>(5.0F*std::sin(x*0.07F+phase));
            band.pixel(x,y,bottom,static_cast<unsigned>(intensity * (2.0F + luminance*2.0F)));
        }
    }
}
}

bool renderRows(ArrayView<std::uint16_t> buffer, int firstRow, int rowCount,
                const SimulationWorld& world) noexcept {
    const float time = static_cast<float>((world.tickCount() % 216000U) * world.config().fixedTimeStep);
    return renderActorsRows(buffer,firstRow,rowCount,world,
                           {world.fish().fish(),world.habitatLife().animals()},time);
}

bool renderActorsRows(ArrayView<std::uint16_t> buffer, int firstRow, int rowCount,
                     const SimulationWorld& world, const SceneActors& actors, float time) noexcept {
    if (firstRow < 0 || firstRow >= height || rowCount <= 0 || rowCount > height-firstRow ||
        buffer.size() < static_cast<std::size_t>(width*rowCount)) return false;
    auto light = world.environment().sample();
    light.ambient*=actors.brightness;
    light.red*=actors.brightness;
    light.green*=actors.brightness;
    light.blue*=actors.brightness;
    light.caustics*=actors.clarity;
    const Tone tone{light};
    const Band band{buffer,firstRow,firstRow+rowCount};
    const bool marine = world.config().habitat == Habitat::Marine;
#ifdef CYBERFISH_PRISM_TOUR
    tour::backdrop(buffer.begin(),firstRow,rowCount);
#else
    if (marine) {
        drawOcean(band,world,tone,time);
    } else {
#ifdef CYBERFISH_PRISM_CANDIDATE
        paintPrismBackdrop(band,tone);
#else
        const auto* source = art::background + firstRow * width;
        std::transform(source, source + width * rowCount, buffer.begin(),
                       [&tone](std::uint16_t pixel) { return tone.apply(pixel); });
        if (world.effects().caustics) drawCaustics(band,tone,time,light.caustics);
#endif
#ifdef CYBERFISH_PRISM_MOTION
        drawPrismDepth(band,world,tone,time);
#endif
        drawReeds(band,world,tone,time,false);
    }
#endif
    const auto fish = actors.fish;
    std::array<const Fish*,64> ordered{};
    const auto count = std::min(fish.size(),ordered.size());
    for (std::size_t i = 0; i < count; ++i) ordered[i] = &fish[i];
    std::sort(ordered.begin(),ordered.begin()+count,[](auto left,auto right) {
        return depth(left->id) < depth(right->id);
    });
    for (std::size_t i = 0; i < count; ++i) {
#ifdef CYBERFISH_PRISM_MOTION
        const auto index=static_cast<std::size_t>(ordered[i]-fish.begin());
        drawFish(band,*ordered[i],time,index<actors.swim.size() ? &actors.swim[index] : nullptr);
#else
        drawFish(band,*ordered[i],time);
#endif
    }
    for (const auto& animal : actors.animals) drawHabitatAnimal(band,animal,world.config(),tone);
    for (const auto& food : actors.food) {
        const int x=static_cast<int>(food.position.x), y=static_cast<int>(food.position.y);
        band.pixel(x,y,food.plankton ? rgb(146,221,212):rgb(255,194,80));
    }
    for (std::size_t i = 0; i < world.food().capacity(); ++i) {
        const auto& food = world.food().particle(i);
        if (!food.active) continue;
        const int x = static_cast<int>(food.position.x), y = static_cast<int>(food.position.y);
        band.pixel(x,y,rgb(255,224,121));
        band.pixel(x+1,y,rgb(235,132,55));
        band.pixel(x,y+1,rgb(196,99,34));
    }
    for (const auto& particle : world.particles().particles()) {
        if (!particle.active) continue;
        const int x = static_cast<int>(particle.position.x), y = static_cast<int>(particle.position.y);
        if (particle.kind == ParticleKind::Bubble) {
            if (!world.effects().bubbles) continue;
            const float fade = 1.0F - particle.age / particle.lifetime;
            band.pixel(x,y,rgb(231,255,224),static_cast<unsigned>(8.0F * fade));
            band.pixel(x+1,y+1,rgb(178,227,212),static_cast<unsigned>(5.0F * fade));
        } else if (particle.kind == ParticleKind::Silt || particle.kind == ParticleKind::Dust) {
            if (world.effects().silt) band.pixel(x,y,rgb(167,195,156),4);
        } else if (particle.kind == ParticleKind::Ripple) {
            const int reach = static_cast<int>(std::ceil(particle.radius));
            if (y + reach < band.top || y - reach >= band.bottom) continue;
            for (int step = 0; step < 24; ++step) {
                const float phase = step * (6.283185307F/24.0F);
                band.pixel(x+static_cast<int>(std::cos(phase)*particle.radius),
                           y+static_cast<int>(std::sin(phase)*particle.radius),rgb(201,238,217),5);
            }
        }
    }
#ifndef CYBERFISH_PRISM_TOUR
    if (!marine) drawReeds(band,world,tone,time,true);
#endif
    return true;
}
}
