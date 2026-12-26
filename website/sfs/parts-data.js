/* SFS reference inventory.
 * Values are compiled from the public Spaceflight Simulator parts guide,
 * which attributes the numeric specifications to the community wiki.
 * Do not treat these as official Veyra simulation constants.
 */
window.VEYRA_SFS_PARTS = [
 {name:"Hawk Engine",category:"engine",role:"Liquid main engine",mass:"3.5 t",thrust:"120 tf",isp:"240 s",propellant:"RP-1 / LOX",availability:"Base game",note:"High-thrust first-stage engine."},
 {name:"Peregrine Engine",category:"engine",role:"Liquid main engine",mass:"2 t",thrust:"75 tf",isp:"180 s",propellant:"RP-1 / LOX",availability:"Career unlock",note:"Career-mode engine; values listed in the public parts guide."},
 {name:"Valiant Engine",category:"engine",role:"Liquid main engine",mass:"2–2.5 t*",thrust:"40 tf",isp:"280 s",propellant:"Methalox",availability:"Base game",note:"Mass differs between two community wiki tables."},
 {name:"Kolibri Engine",category:"engine",role:"Compact liquid engine",mass:"0.5 t",thrust:"15 tf",isp:"260 s",propellant:"Methalox",availability:"Base game",note:"Low-mass engine suited to smaller upper stages."},
 {name:"Titan Engine",category:"engine",role:"Heavy liquid engine",mass:"12 t",thrust:"400 tf",isp:"240 s",propellant:"RP-1 / LOX",availability:"Parts expansion",note:"High-thrust engine for heavy launch stages."},
 {name:"Frontier Engine",category:"engine",role:"Hydrolox engine",mass:"6 t",thrust:"100 tf",isp:"290 s",propellant:"Hydrolox",availability:"Parts expansion",note:"Higher specific impulse than the first-stage engines listed."},
 {name:"Ion Engine",category:"engine",role:"Electric propulsion",mass:"0.5 t",thrust:"1.5 tf",isp:"1,200 s (1,800 realistic)",propellant:"Xenon / Krypton",availability:"Parts expansion",note:"Very efficient, low-thrust propulsion for long transfers."},
 {name:"RCS Thrusters",category:"engine",role:"Reaction control",mass:"0.05 t",thrust:"1.5 tf",isp:"120 s",propellant:"Any fuel type",availability:"Base game",note:"Small attitude and translation thrusters."},
 {name:"4×2 Fuel Tank",category:"tank",role:"Liquid propellant tank",mass:"5 t dry",thrust:"—",isp:"—",propellant:"4.5 t fuel capacity",availability:"Base game",note:"Fuel is listed as 90% of the tank's full mass."},
 {name:"4×4 Fuel Tank",category:"tank",role:"Liquid propellant tank",mass:"10 t dry",thrust:"—",isp:"—",propellant:"9 t fuel capacity",availability:"Base game",note:"Fuel is listed as 90% of the tank's full mass."},
 {name:"4×6 Fuel Tank",category:"tank",role:"Liquid propellant tank",mass:"15 t dry",thrust:"—",isp:"—",propellant:"13.5 t fuel capacity",availability:"Base game",note:"Fuel is listed as 90% of the tank's full mass."},
 {name:"4×8 Fuel Tank",category:"tank",role:"Liquid propellant tank",mass:"20 t dry",thrust:"—",isp:"—",propellant:"18 t fuel capacity",availability:"Base game",note:"Fuel is listed as 90% of the tank's full mass."},
 {name:"4×2.5 Solid Booster",category:"booster",role:"Solid rocket booster",mass:"10 t",thrust:"50 tf",isp:"—",propellant:"8 t solid fuel",availability:"Base game",note:"Cannot be throttled or shut down once ignited."},
 {name:"4×9 Solid Booster",category:"booster",role:"Solid rocket booster",mass:"20 t",thrust:"100 tf",isp:"—",propellant:"16 t solid fuel",availability:"Base game",note:"Cannot be throttled or shut down once ignited."},
 {name:"Parachute",category:"utility",role:"Recovery system",mass:"0.4–0.5 t*",thrust:"—",isp:"—",propellant:"—",availability:"Base game",note:"Public sources disagree on mass; Earth guide lists deployment at or below 2,500 m and 250 m/s."},
 {name:"Solar Panel",category:"utility",role:"Power / visual utility",mass:"0.5–1 t",thrust:"—",isp:"—",propellant:"—",availability:"Parts expansion",note:"The cited 1.6 guide describes panels as cosmetic in that version."},
 {name:"Rover Wheel",category:"utility",role:"Surface mobility",mass:"0.3–0.5 t",thrust:"—",isp:"—",propellant:"—",availability:"Parts expansion for large",note:"Small and large wheel variants."},
 {name:"Heat Shield",category:"utility",role:"Thermal protection",mass:"0.5–1.5 t",thrust:"—",isp:"—",propellant:"—",availability:"Small base / large expansion",note:"Multiple widths and mass variants."},
 {name:"Docking Port",category:"structure",role:"Orbital connection",mass:"0.19 / 0.4 / 0.6 t",thrust:"—",isp:"—",propellant:"—",availability:"Small base / large expansion",note:"Small, medium and large variants."},
 {name:"Structural Part",category:"structure",role:"Connector / frame",mass:"0.05–1.6 t",thrust:"—",isp:"—",propellant:"—",availability:"Large sizes expansion",note:"Cited range covers 1×1 through 16×2 sizes."}
];
window.VEYRA_SFS_PARTS_SOURCE = {
 title:"Spaceflight Simulator Parts List",
 url:"https://spaceflightsimulator.org/parts/",
 version:"1.6 reference values",
 checked:"7 December 2026",
 caveat:"The guide attributes values to the community wiki and reports conflicting masses for some parts. The 1.7 beta has additional engines with incomplete public stats."
};