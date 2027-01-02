/**
 * @file
 * The library of objects, and sceneries that are made of them. An object is one or a few models of the game that belong together. They were chosen from all 898 songs of
 * the arcade: each one is used by at least four of them.
 */
#pragma once
#include "stage.hpp"
namespace editor {
/** An object of the library. */
struct Object {
    const char* name;                  ///< What it is called.
    int group;                         ///< Number in #kGroups.
    const char* models;                ///< Its models, with a space between them. A ~ is a space in a name.
    Vec lo,hi;                         ///< Its lowest and highest corner.
    bool lines;                        ///< The arcade mostly draws its lines only.
    int songs;                         ///< How many songs of the arcade use it.
    Vec extent()const{return hi-lo;}
    double most()const{const auto e=extent();return std::max({e.x,e.y,e.z,1e-3});}
    /** It lies in the plane of the ground, with its top ahead. */
    bool flat()const{return extent().y<most()*.05;}
    /** It is flat and stands upright. */
    bool upright()const{return !flat()&&extent().z<most()*.05;}
    /** It is made of strokes, see `letters.hpp`. */
    const char* text()const{return models[0]=='#'?models+1:nullptr;}
};
inline constexpr const char* kGroups[]={"Sky and space","Crystals and ice","Rings and circles","Tunnels","Floors and walls","Solid shapes","Flat shapes and signs","Machines and signals","City and road","Castles and halls","Night and Halloween","Plants and land","Fire, storm and water","Animals","Music","Party and hearts","Japanese","Clocks, books and paint","Hands and cards","Letters"};
inline const Object kObjects[]={
#include "objects.inc"
};
constexpr int kTunnelGroup=3;          ///< These are ridden through and stretched.
/** Number of an object, or -1. */
inline int findObject(const std::string& name){for(size_t i=0;i<std::size(kObjects);++i)if(name==kObjects[i].name)return int(i);return -1;}
/** One kind of object in a scenery. */
struct Ply {
    int way=-1;                        ///< A #Way, -1 for none.
    const char* object="";             ///< Name in the library.
    double size=6,                     ///< Its largest side.
        rate=1;                        ///< How many there are in four beats.
    int color=0,motion=0,lines=0;      ///< See #Layer.
    double alpha=1;                    ///< Its opacity.
};
/** A scenery out of objects of the library. */
struct Kit {
    const char* name;                  ///< What it is called.
    const char* group;                 ///< Where it stands in the list.
    double bright;                     ///< How bright the background is.
    int pattern[2];                    ///< Patterns of the background.
    Ply ply[7];                        ///< What can be seen.
};
inline const Kit kKits[]={
    // space
    {"Stardust","Space",.5,{5,3},{{THROUGH,"Ring of stars",27,.5,1,1},{BESIDE,"Star",7,1,2,1,2},{FLOATING,"Four-point star",3.4,2,1,1},{FALLING,"Shooting star",7,1.5,4},{GROUND,"Star outline",9,1,0,1,0,.6},{BACKDROP,"Star dust",60,1,1,0,1,.9},{UNDERNEATH,"Turning rays",44,1,0,1,0,.22}}},
    {"Moonlight","Space",.38,{4,0},{{BACKDROP,"Full moon",44,1,1,0,2,.5},{BACKDROP,"Small clouds",60,1,0,0,2,.35},{FLOATING,"Sparkle",3,2,4,4},{GROUND,"Drifting mist",16,1.5,0,0,2,.35},{BESIDE,"Crescent moon",7,.5,1,4},{FLYING,"Bat",3,.5,3}}},
    {"Warp speed","Space",.5,{2,5},{{THROUGH,"Hoop tunnel",30,1,0,1,1,.8},{FALLING,"Flying streaks",26,3,4,0,1,.9},{THROUGH,"Line tunnel",36,1,1,0,1,.7},{FLOATING,"Sparkle",2.6,2,4},{BACKDROP,"Star field",70,1,1,0,1,.9}}},
    {"Constellations","Space",.34,{0,4},{{FLOATING,"Constellation",13,1.5,1,1,1,.9},{GROUND,"Constellation",20,1,0,1,1,.5},{BACKDROP,"Star field",70,1,4,0,1,.9},{THROUGH,"Thin ring",27,.5,1,0,0,.6},{POPPING,"Sparkle",7,1,4}}},
    {"Saucer attack","Space",.42,{6,2},{{FLYING,"Flying saucer",7,1,0,1,3},{BACKDROP,"Full moon",40,1,1,0,2,.35},{GROUND,"Grid floor",40,.5,0,0,1,.5},{POPPING,"Lightning sign",7,1,2},{FLOATING,"Star",3,1.5,1,1}}},
    // city and machines
    {"Skyline","City",.4,{0,2},{{AVENUE,"Skyscraper and its lights",24,1,0,3,3},{FLOOR,"Grid floor",46,1,0,0,1,.5},{BACKDROP,"Skyline and its lights",70,1,1,0,2,.5},{BESIDE,"Street lamp",9,2,1},{FLOATING,"Sparkle",2.4,1.5,4}}},
    {"Highway","City",.4,{2,5},{{ALONG,"Road",11,1,3,0,2,.9},{AVENUE,"Guard rail",13,2,1},{FLYING,"Car",6,1.2,2,0,3},{BESIDE,"Street lamp",11,2,1},{BACKDROP,"Skyline and its lights",70,1,0,0,2,.5},{THROUGH,"Arch",28,.4,0,0,1}}},
    {"Business district","City",.5,{1,0},{{AVENUE,"Tall city block",22,1.2,0,3,3},{BESIDE,"Office building",17,.7,1,3,3},{FLOOR,"Tile floor",40,1,0,0,2,.35},{GROUND,"Town model",26,.5,2,0,1,.6}}},
    {"Night train","City",.36,{5,2},{{ALONG,"Railway track",5,1,1,0,2,.9},{THROUGH,"Steel frame tunnel",26,.5,0,0,1,.9},{BESIDE,"Street lamp",10,2,2},{BACKDROP,"Skyline and its lights",72,1,0,0,2,.5},{FALLING,"Flying streaks",22,2,1,0,1,.6}}},
    {"Mainframe","Machines",.38,{1,6},{{FLOOR,"Circuit board",42,1,0,0,1,.8},{AVENUE,"Cube",7,1.5,0,3,3},{FLOATING,"Circuit lines",12,1,1},{FLOATING,"Light digits 0 to 9",3,2.5,1,3},{THROUGH,"Square tunnel",30,.5,0,0,1,.6}}},
    {"Laboratory","Machines",.42,{4,1},{{AVENUE,"Double helix",26,.8,0,1,0},{FLOATING,"Helix, beads",16,1,1,1},{FLOOR,"Honeycomb",34,1,0,0,1,.6},{THROUGH,"Hexagon outline",28,.5,1,2},{FLOATING,"Wire polyhedron",5,1,2,1}}},
    {"Television","Machines",.55,{6,1},{{AVENUE,"Old television",7,1.6,1,3,3},{GROUND,"Random tiles",34,1,0,0,2,.35},{FLOATING,"Lightning sign",4,1.5,2,4},{BACKDROP,"Checkered board",60,1,0,1,2,.16},{FLOATING,"Light digits 0 to 9",3,1.5,1,3}}},
    {"Factory","Machines",.4,{2,5},{{BESIDE,"Gear",16,1,0,2,3},{AVENUE,"Chain",16,1.2,1,0,0},{ALONG,"Railway track",5,1,3,0,2,.9},{THROUGH,"Machine ring",28,.5,2,2},{GROUND,"Gear",24,1,3,2,2,.7},{POPPING,"Hazard sign",7,.5,2}}},
    // tunnels and shapes
    {"Neon tunnel","Abstract",.45,{2,1},{{THROUGH,"Round tunnel",28,1,0,0,1,.8},{THROUGH,"Wire hoops",25,1,1,1,1},{FALLING,"Flying streaks",20,2,4,0,1,.7},{FLOATING,"Sparkle",2.5,1.5,2}}},
    {"Checker tunnel","Abstract",.5,{5,1},{{THROUGH,"Checkered tunnel",29,1,0,1,2,.7},{THROUGH,"Block tunnel",35,1,1,1,1,.6},{FLOATING,"Checkered ball",4,1.5,2,1}}},
    {"Arrow rush","Abstract",.6,{5,2},{{THROUGH,"Arrow tunnel",30,1,1,1,2,.8},{FLYING,"Chevron",8,2,2,3},{AVENUE,"Arrow",7,2,0,3},{GROUND,"Stripes",26,1,0,0,2,.3},{UNDERNEATH,"Turning rays",46,1,0,1,0,.25}}},
    {"Cube storm","Abstract",.62,{1,3},{{FLOATING,"Cube",4,3,0,1,3},{FLOATING,"Checkered cube",5,1.5,1,1},{GROUND,"Sliced cube",10,1.5,2,1},{THROUGH,"Ring of cubes",28,.5,1,1,2},{BACKDROP,"Wire lattice",60,1,0,1,1,.3}}},
    {"Spheres","Abstract",.66,{4,3},{{FLOATING,"Ball",5,2,0,3,3},{FLOATING,"Banded ball",6,1.2,1,1},{GROUND,"Peeled ball",13,1,2,1},{FLOATING,"Pixel ball",6,1,0,1,1},{THROUGH,"Beaded ring",27,.5,4,1}}},
    {"Kaleidoscope","Abstract",.8,{3,5},{{THROUGH,"Magic circle",30,1,1,1,1},{THROUGH,"Broken rings",27,.5,5,1},{GROUND,"Hexagon",12,1.5,5,2,2,.5},{FLOATING,"Triangle",5,2,5,1},{UNDERNEATH,"Burst rays",46,1,0,1,0,.25}}},
    {"Origami","Abstract",.75,{3,1},{{FLYING,"Bird",5,1.5,4,4},{FLOATING,"Folded star",5,1.5,1,1},{FLYING,"Paper fish",5,1,2,4,2},{GROUND,"Triangle outline",14,1.5,0,2},{AVENUE,"Paper windmill",6,1.5,5,1,2}}},
    // nature
    {"Cherry blossom","Nature",.75,{3,0},{{FALLING,"Cherry petal",1.6,8,1,1,2},{AVENUE,"Bare tree",17,1,3,0,2},{FLOATING,"Cherry blossom",3.6,2,0,1,2},{GROUND,"Plum blossom",9,1.5,0,1,2,.55},{BACKDROP,"Full moon",36,1,4,0,2,.3}}},
    {"Rose garden","Nature",.5,{4,5},{{BESIDE,"Rose",8,1.5,0,3,2},{FALLING,"Rose petal",1.7,6,0,1,2},{GROUND,"Rose",16,1,0,1,2,.5},{THROUGH,"Petal wreath",28,.4,1,1},{AVENUE,"Iron fence",10,1,1,0,0,.8}}},
    {"Autumn road","Nature",.6,{0,3},{{FALLING,"Maple leaf",2.2,6,5,1,2},{AVENUE,"Round tree",13,1,0,0,2},{GROUND,"Maple leaf",9,2,2,1,2,.5},{BACKDROP,"Mountain ridge",80,1,3,0,2,.6},{FLYING,"Bird",3,.7,4,4}}},
    {"Winter forest","Nature",.7,{4,0},{{AVENUE,"Fir tree",15,1.5,0,0,2},{FALLING,"Snowflake",2,6,4,1,2},{BACKDROP,"Mountain peak",70,1,4,0,1,.5},{GROUND,"Snowflake",13,1,1,1,2,.4},{FLOATING,"Crystal cluster",6,1,1,1}}},
    {"Palm beach","Nature",.95,{5,0},{{AVENUE,"Palm trunk",16,1,2,0,2},{BESIDE,"Palm leaf",11,1.5,0,4,2},{FLOOR,"Ripple floor",50,1,1,0,1,.5},{BACKDROP,"Full moon",40,1,2,0,2,.6},{FLYING,"Bird",3.5,1,4,4}}},
    {"Jungle","Nature",.45,{0,2},{{AVENUE,"Palm leaf",16,2,0,4,2},{BESIDE,"Grass",11,2,1,4,2},{AVENUE,"Bamboo and its leaves",22,1.5,0,0,2},{FLYING,"Butterfly",3.4,2,2,4},{THROUGH,"Bare branch",28,.4,3,0,2}}},
    {"Mountains","Nature",.8,{0,3},{{BACKDROP,"Mountain ridge",90,1,0,0,2,.7},{AVENUE,"Mountain peak",26,.8,3,0,3},{GROUND,"Cloud group",34,2,4,0,2,.35},{FLYING,"Bird",3.5,1,4,4},{FLOOR,"Rolling hills",60,.6,0,0,1,.5}}},
    {"Desert ruins","Nature",.7,{2,4},{{AVENUE,"Pyramid, three sides",22,.7,0,0,3},{BESIDE,"Column, broken",13,1.5,1,0,3},{BACKDROP,"Full moon",46,1,2,0,2,.6},{FLOOR,"Rolling hills",58,.7,0,0,1,.6},{FALLING,"Flying streaks",18,1.5,1,0,1,.5},{GROUND,"Boulder",5,1.5,3,0,3}}},
    {"Crystal cave","Nature",.42,{4,1},{{AVENUE,"Crystal column",15,1.3,0,0,3},{BESIDE,"Crystal cluster",12,1.2,1,1},{FLOATING,"Double pyramid",4,2,2,1,3},{GROUND,"Pointed crystal",18,1,0,0,0,.8},{THROUGH,"Ring of lines",29,.4,1,1}}},
    {"Flower field","Nature",1,{3,5},{{GROUND,"Daisy",8,3,5,1,2,.7},{FLOATING,"Pointed flower",4,2,0,1,2},{FLYING,"Butterfly",3.6,2,5,4},{FALLING,"Cherry petal",1.4,3,4,1,2},{THROUGH,"Petal wreath",27,.4,2,1}}},
    // water, fire and weather
    {"Deep sea","Water and weather",.5,{4,2},{{FLYING,"Goldfish",5,2,2,4},{FLYING,"Paper fish",4,2.5,1,4},{FLOOR,"Ripple floor",50,1,0,0,1,.5},{FLOATING,"Wire ball, upright",3,3,1},{BACKDROP,"Wave floor",80,1,0,0,1,.4}}},
    {"Rainy night","Water and weather",.3,{0,4},{{FALLING,"Rain",28,3,1,0,1,.5},{GROUND,"Water rings",15,4,0,3,0,.8},{AVENUE,"Street lamp",11,1.5,2},{FLOATING,"Paper umbrella and its stick",6,1,5,1,2},{BACKDROP,"Small clouds",60,1,0,0,2,.3}}},
    {"Thunderstorm","Water and weather",.4,{6,2},{{POPPING,"Lightning, forked",17,2,4},{POPPING,"Lightning, broken",15,1,1},{FALLING,"Rain",28,3,1,0,1,.5},{GROUND,"Cloud group",36,2.5,3,0,2,.5},{BACKDROP,"Lightning, wide",60,1,0,3,0,.5}}},
    {"Inferno","Water and weather",.55,{2,6},{{AVENUE,"Wall of fire",17,1.6,0,4,2},{THROUGH,"Swirling flames",30,.7,1,1,2,.8},{FLOATING,"Flame",5,2,2,4,2},{GROUND,"Crack",22,1.5,1,0,0},{UNDERNEATH,"Burst rays",46,1,0,1,0,.3}}},
    // castles and night
    {"Fairy castle","Castles",.7,{4,3},{{BACKDROP,"Castle",50,1,1,0,2,.6},{AVENUE,"Column, whole",16,1.5,4,0,3},{FLOATING,"Star",3.4,2,2,1,2},{ALONG,"Steps and their sides",12,1,0,0,3,.7},{FLOATING,"Balloon",5,1,5,4}}},
    {"Cathedral","Castles",.34,{4,0},{{AVENUE,"Arched window",17,1.5,1,3,2},{AVENUE,"Column, whole",20,1,0,0,3},{BESIDE,"Stained glass, in pieces",15,.5,5,0,2},{FLOATING,"Feather",3.4,1.5,4,4},{THROUGH,"Arched tunnel",30,.4,0,0,1,.7}}},
    {"Ancient temple","Castles",.6,{2,4},{{AVENUE,"Column, whole",18,2,1,0,3},{BACKDROP,"Temple",70,1,0,0,1,.6},{BESIDE,"Column, broken",13,1,2,0,3},{FLOOR,"Stone wall",44,1,3,0,2,.4},{POPPING,"Rune ring",18,1,1}}},
    {"Mirror hall","Castles",.5,{1,3},{{AVENUE,"Ornate mirror",14,1.5,1,0,0},{BESIDE,"Door and frame",12,.8,0,3,2},{FLOOR,"Checkerboard",42,1,0,0,2,.35},{FLOATING,"Wine glass",5,1,2,1},{THROUGH,"Lace ring",29,.4,4,1}}},
    {"Spiral stairs","Castles",.5,{4,5},{{AVENUE,"Spiral stairs",26,.7,0,1},{ALONG,"Steps and their sides",11,1,1,0,3,.8},{FLOATING,"Bird cage",7,1,2,4},{FLOATING,"Feather",3.4,1.5,4,4},{BACKDROP,"Full moon",38,1,1,0,2,.35}}},
    {"Graveyard","Night",.3,{0,4},{{AVENUE,"Iron fence",12,1.5,1,0,0},{BESIDE,"Coffin",8,1,0,3,3},{AVENUE,"Bare tree",19,.8,3,0,2},{FLYING,"Bat",4,2,4,4,2},{BACKDROP,"Crescent moon",34,1,2,0,2,.7},{GROUND,"Skull",9,1,1,3,2,.6}}},
    {"Haunted house","Night",.36,{6,1},{{FLOATING,"Skull",5,1.5,4,4,2},{THROUGH,"Spider web",29,.5,1,0,0},{FLYING,"Bat",4,2,0,4,2},{BESIDE,"Reaching hand",12,1.2,2,3,2},{GROUND,"Eye",11,1.5,0,3,2,.7},{BESIDE,"Black cat",7,.7,3,0,2}}},
    {"Black cats","Night",.6,{5,3},{{AVENUE,"Black cat",9,1.2,3,4,2},{GROUND,"Paw print",7,3,1,0,2,.6},{FLOATING,"Cat face",5,1.5,0,4,2},{BACKDROP,"Full moon",44,1,2,0,2,.5},{FLOATING,"Star",2.6,1.5,4,1}}},
    {"Dragon's flight","Night",.5,{2,6},{{FLYING,"Dragon, winged",15,.8,0,4},{FLYING,"Dragon, long",20,.6,1,4},{GROUND,"Cloud group",34,2.5,3,0,2,.45},{BACKDROP,"Mountain ridge",86,1,3,0,2,.6},{POPPING,"Flame",9,1,2}}},
    {"Angel wings","Night",.9,{3,4},{{AVENUE,"Wing",15,1.3,4,4,2},{FALLING,"Feather",2.6,5,4,1,2},{THROUGH,"Ring",27,.5,1,1,0,.7},{GROUND,"Cloud group",32,2,1,0,2,.35},{FLOATING,"Sparkle",3,2,2}}},
    // music and party
    {"Concert","Music and party",.55,{1,5},{{AVENUE,"Electric guitar",11,1.5,0,4},{FLOATING,"Eighth note",5,2,1,4},{FLOATING,"Double note",6,1.2,2,4},{UNDERNEATH,"Turning rays",46,1,0,1,0,.3},{POPPING,"Burst rays",14,1,2}}},
    {"Piano","Music and party",.5,{1,4},{{ALONG,"Piano keys",16,1,4,0,2,.9},{FLOATING,"Quarter note",5,2,1,4},{FLOATING,"Treble clef",8,1,2,4},{BACKDROP,"Full moon",36,1,0,0,2,.3},{THROUGH,"Ring",27,.3,1,1}}},
    {"Jazz club","Music and party",.45,{5,4},{{BESIDE,"Trumpet",11,1.3,2,4},{FLOATING,"Wine glass",6,1,1,4},{FLOATING,"Treble clef",8,1,0,4},{BACKDROP,"Skyline and its lights",66,1,0,0,2,.5},{GROUND,"Dot floor",26,1.5,2,0,2,.35}}},
    {"Carnival","Music and party",.8,{3,5},{{AVENUE,"Balloon",7,2,5,4},{BESIDE,"Merry-go-round",15,.7,1,1},{BACKDROP,"Ferris wheel",60,1,2,1,0,.5},{FALLING,"Confetti",7,2.5,5,1},{FLOATING,"Streamer",7,1.5,5,1}}},
    {"Fireworks","Music and party",.36,{5,0},{{POPPING,"Firework, full",17,2,5},{POPPING,"Firework needles",14,2,1},{POPPING,"Firework dots",13,2,2},{BACKDROP,"Skyline and its lights",70,1,0,0,2,.45}}},
    {"Sweet hearts","Music and party",.95,{3,1},{{FLOATING,"Heart",4.6,2.5,0,3,2},{FLOATING,"Heart outline",6,1.5,4,4},{GROUND,"Heart floor",30,1,1,0,2,.4},{THROUGH,"Heart outline",29,.5,4,3},{FLOATING,"Bow",5,1,2,4}}},
    {"Tea party","Music and party",.9,{1,3},{{AVENUE,"Cup",7,1.5,4,1,3},{FLOATING,"Cake",5,1.3,2,1,3},{BESIDE,"Apple",5,1,0,3,3},{FLOOR,"Checkerboard",40,1,1,0,2,.35},{FLOATING,"Bow",5,1,0,4}}},
    {"Gold rush","Music and party",.7,{5,3},{{FALLING,"Coin and its rim",2.6,6,2,1,2},{AVENUE,"Coin and its rim",9,1.5,1,1,3},{FLOATING,"Pendant gem",4,1.5,5,1,3},{UNDERNEATH,"Turning rays",46,1,0,1,0,.3},{GROUND,"Flat diamond",12,1.5,1,3,2,.5}}},
    // japan
    {"Shrine path","Japan",.5,{0,4},{{THROUGH,"Shrine gate",30,1,0,0,3},{AVENUE,"Stone lantern",9,2,1,0,3},{FALLING,"Cherry petal",1.6,5,1,1,2},{BACKDROP,"Full moon",40,1,2,0,2,.45},{FLOATING,"Paper umbrella and its stick",6,.7,5,1}}},
    {"Festival","Japan",.6,{5,3},{{AVENUE,"Folding fan",10,2,5,4,2},{FLOATING,"Paper windmill",6,1.5,5,1},{POPPING,"Firework, full",15,1.5,2},{AVENUE,"Stone lantern",8,1,1,0,3},{GROUND,"Folding fan",17,1,0,1,2,.5}}},
    {"Paper house","Japan",.55,{4,0},{{AVENUE,"Paper screen",15,2,4,0,0},{FLOOR,"Tile floor",40,1,0,0,2,.3},{FLOATING,"Yin and yang",6,1,2,1},{AVENUE,"Bamboo and its leaves",20,1,0,0,2},{FALLING,"Maple leaf",2,3,1,1,2}}},
    // stories
    {"Old library","Stories",.45,{1,4},{{AVENUE,"Closed book",9,1.7,0,3,3},{FLOATING,"Open book",8,1.2,1,4,3},{FLOATING,"Feather",3.4,1.5,4,4},{FLOATING,"Clock numerals",12,.6,2,2},{ALONG,"Steps and their sides",11,1,3,0,3,.7}}},
    {"Ink and brush","Stories",.85,{0,1},{{POPPING,"Ink splash",16,1.5,3},{BESIDE,"Brush stroke",16,1.3,3,3,2},{THROUGH,"Brush ring",29,.5,3,1,2},{GROUND,"Paint burst",20,1.5,0,3,2,.6},{FLOATING,"Ink splash",5,1.5,2,0,2}}},
    {"Comic book","Stories",.9,{5,3},{{POPPING,"Burst rays",18,2,2},{AVENUE,"Speech bubble",9,1.5,4,3,2},{FLOATING,"Lightning sign",5,2,2,4},{GROUND,"Dot floor",26,2,1,0,2,.45},{UNDERNEATH,"Turning rays",48,1,0,1,2,.3}}},
    {"Swords","Stories",.5,{6,2},{{AVENUE,"Sword",15,1.6,1,0,2},{FLOATING,"Sword",8,1,2,1},{POPPING,"Crack",17,1,4},{THROUGH,"Magic circle",29,.5,0,1,1},{GROUND,"Crack",24,1,0,0,0}}},
    {"Toy box","Stories",.95,{1,3},{{FLOATING,"Cube in six faces",5,2,5,1,2},{FALLING,"Confetti",7,2,5,1},{AVENUE,"Scissors",9,1,2,4,2},{FLOATING,"Computer key",5,1,1,1,3},{AVENUE,"Headphones",9,1,0,4}}},
    {"Running horses","Stories",.65,{2,0},{{FLYING,"Horse",10,1.6,1,4,3},{BACKDROP,"Mountain ridge",84,1,0,0,2,.6},{FLOOR,"Shallow valley",56,.7,0,0,1,.5},{FALLING,"Flying streaks",18,2,4,0,1,.6},{BESIDE,"Grass",7,1.5,2,4,2}}},
    {"Broken heart","Stories",.4,{4,6},{{FLOATING,"Broken heart",6,1.3,0,4,2},{BESIDE,"Stitched heart",9,1,1,3,2},{FALLING,"Rose petal",1.7,4,0,1,2},{GROUND,"Broken glass and its edges",18,1,4,0,0,.7},{FALLING,"Falling drops",9,2,1,0,2}}},
    {"Pixel world","Stories",.7,{6,1},{{FLOATING,"Pixel heart",5,2,0,3,2},{FLOATING,"Pixel ball",6,1.3,1,1},{FLOOR,"Random tiles",38,1,0,0,2,.4},{AVENUE,"Checkered cube",7,1.3,2,3},{FLOATING,"Light digits 0 to 9",3.4,1.5,4,3}}},
    {"Tarot","Stories",.62,{5,3},{{AVENUE,"Spade card",12,1.2,0,4,2},{FLOATING,"Heart card",8,1,2,4,2},{FLYING,"Diamond card",8,1.2,1,0,2},{GROUND,"Spade",13,1.6,0,4,2,.5},{FLOATING,"Diamond suit",5,1,1,4,2},{THROUGH,"Magic circle",30,.5,1,1,1}}},
    {"Menace","Stories",.66,{5,2},{{FLOATING,"Menacing",6,2.4,2,4},{AVENUE,"Pointing hand",13,1,1,4,2},{UNDERNEATH,"Burst rays",50,1,0,1,2,.3},{GROUND,"Zigzag field",22,1.2,0,0,2,.4},{POPPING,"Zigzag",11,1,4}}},
    {"Vampire's mansion","Night",.42,{4,6},{{AVENUE,"Arched window",18,1.3,1,0,2},{BESIDE,"Coffin",9,.9,0,3,3},{FLYING,"Bat",4.4,2.4,3,4,2},{FLOATING,"Knife",7,1.5,4,1,2},{BESIDE,"Hanging chain",15,1,1,4},{BACKDROP,"Crescent moon",40,1,2,0,2,.6}}},
    {"Knife storm","Night",.55,{2,6},{{FALLING,"Knife",5,5,4,0,2},{FLOATING,"Knife",8,2,1,1,2},{AVENUE,"Skeleton hand",13,1,1,3},{THROUGH,"Ring of lines",30,.5,0,1,1},{GROUND,"Crack",24,1.4,0,0,0},{BACKDROP,"Eye",48,1,2,0,2,.3}}},
};
constexpr int kKitCount=int(std::size(kKits));
/** Where an object usually goes when it is added to a section. */
inline int usualWay(const Object& o){return o.group==2||o.group==3?THROUGH:o.group==4?FLOOR:o.flat()?FLOATING:BESIDE;}
/** Name of a scenery, one of the twelve or a kit. */
inline const char* sceneName(int n){return n<SCENES?kScenes[std::max(0,n)]:n<SCENES+kKitCount?kKits[n-SCENES].name:"?";}
/** Where it stands in the list. */
inline const char* sceneGroup(int n){static constexpr const char* old[SCENES]={"Space","Machines","City","Machines","Abstract","Abstract","Water and weather","Abstract","Nature","Nature","Abstract","Music and party"};return n<SCENES?old[std::max(0,n)]:kKits[n-SCENES].group;}
constexpr int kSceneCount=SCENES+kKitCount;
}
