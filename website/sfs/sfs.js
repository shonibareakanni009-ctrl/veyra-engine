(()=>{"use strict";
const canvas=document.getElementById("space"),ctx=canvas.getContext("2d"),radar=document.getElementById("radar"),rctx=radar.getContext("2d"),$=id=>document.getElementById(id),keys=new Set();
const missions=[
{name:"First Flight",tag:"EARTH ASCENT",brief:"Launch from Earth, build horizontal velocity with a gradual gravity turn, and establish a stable low orbit. Atmospheric drag and gravity both shape your ascent.",hint:"Climb vertically, pitch gradually east, then circularize near apoapsis.",targets:[{x:0,y:-6571,label:"LOW EARTH ORBIT"}]},
{name:"Beacon Circuit",tag:"DEEP-SPACE NAVIGATION",brief:"Navigate a long three-point route through open space. Each beacon must be reached in sequence; plan your turns before you arrive.",hint:"Three distant waypoints. Keep your route smooth.",targets:[{x:7200,y:1800,label:"WAYPOINT ALPHA"},{x:-9200,y:4200,label:"WAYPOINT BETA"},{x:-2500,y:-11800,label:"WAYPOINT GAMMA"}]},
{name:"Fuel Discipline",tag:"LONG-RANGE FLIGHT",brief:"A remote relay beacon sits far beyond the local orbital zone. Reach it with at least 45% propellant remaining. Use short burns, coast through the void and avoid unnecessary corrections.",hint:"LONG RANGE · 1,900+ UNITS · RESERVE 45%",fuelReserve:45,targets:[{x:-18500,y:-14500,label:"REMOTE RELAY"}]},
{name:"Precision Docking",tag:"ORBITAL STATION APPROACH",brief:"Find the Veyra Orbital Research Station. Approach its marked docking collar from the correct side, match the station heading and reduce relative speed below 35 m/s before contact.",hint:"DOCKING · ALIGNMENT ±10° · SPEED BELOW 35 m/s",speedLimit:35,headingTolerance:.18,targets:[{x:1580,y:-1080,label:"DOCKING COLLAR"}]}
];
const planet={x:0,y:0,r:6371},station={x:0,y:0,angle:-.85,radius:7500,omega:Math.sqrt(398600.4418/(7500**3))};
let W=innerWidth,H=innerHeight,dpr=1,ship,cam,stars=[],nebula=[],state="ready",last=0,raf=0,fuel=100,elapsed=0,missionIndex=0,targetIndex=0,thrusting=false,particles=[];
const MU=398600.4418,VIEW=.0353,SURFACE_VIEW=.00353,THRUST=.018;
const mission=()=>missions[missionIndex],target=()=>missionIndex===0?(targetIndex===0?{x:0,y:-(planet.r+200),label:"LOW EARTH ORBIT"}:null):missionIndex===3?{x:station.x-Math.cos(station.angle)*158*.12/VIEW,y:station.y-Math.sin(station.angle)*158*.12/VIEW,label:"DOCKING COLLAR"}:mission().targets[targetIndex];
const norm=a=>Math.atan2(Math.sin(a),Math.cos(a));
function resize(){W=innerWidth;H=innerHeight;dpr=Math.min(devicePixelRatio||1,2);canvas.width=Math.round(W*dpr);canvas.height=Math.round(H*dpr);ctx.setTransform(dpr,0,0,dpr,0,0);draw()}
function makeStars(){stars=Array.from({length:1250},()=>({x:(Math.random()-.5)*100000,y:(Math.random()-.5)*85000,size:Math.random()*1.55+.25,alpha:Math.random()*.75+.18,phase:Math.random()*6.28,depth:Math.random()*.65+.35}));nebula=Array.from({length:12},()=>({x:(Math.random()-.5)*70000,y:(Math.random()-.5)*60000,r:3000+Math.random()*6500,h:Math.random()<.5?205:265,a:.025+Math.random()*.035}))}
function reset(){ship={x:0,y:-(planet.r+.04),vx:.4651,vy:0,angle:-Math.PI/2,r:.04,grounded:true};cam={x:0,y:ship.y};station.angle=-.85;station.x=Math.cos(station.angle)*station.radius;station.y=Math.sin(station.angle)*station.radius;fuel=100;elapsed=0;targetIndex=0;particles=[];state="ready";makeStars();hud();panel("ready");draw()}
function surfacePoint(x,y){const radius=Math.max(.000001,Math.hypot(x-planet.x,y-planet.y)),angle=Math.atan2(y-planet.y,x-planet.x);return{x:planet.r*norm(angle+Math.PI/2),alt:radius-planet.r}}
function surfaceBlend(){if(missionIndex!==0||!ship)return 0;const altitude=Math.max(0,Math.hypot(ship.x-planet.x,ship.y-planet.y)-planet.r),t=Math.max(0,Math.min(1,(altitude-65)/90));return 1-t*t*(3-2*t)}
function screen(x,y){if(missionIndex===0&&cam){const blend=surfaceBlend(),point=surfacePoint(x,y),camera=surfacePoint(cam.x,cam.y),surfaceX=W/2+(point.x-camera.x)*SURFACE_VIEW,surfaceY=H*.68-(point.alt-camera.alt)*SURFACE_VIEW,spaceX=W/2+(x-cam.x)*VIEW,spaceY=H/2+(y-cam.y)*VIEW;return{x:surfaceX*blend+spaceX*(1-blend),y:surfaceY*blend+spaceY*(1-blend)}}return{x:W/2+(x-cam.x)*VIEW,y:H/2+(y-cam.y)*VIEW}}
let activePartCategory="all";
function setHubPage(name){
 document.querySelectorAll(".hub-page").forEach(page=>page.classList.toggle("active",page.id==="page-"+name));
 if(name==="workshop")renderParts();
}
function escapeText(value){
 return String(value??"").replace(/[&<>"']/g,ch=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[ch]));
}
function renderParts(){
 const host=$("parts-grid");if(!host)return;
 const query=($("part-search")?.value||"").trim().toLowerCase();
 const parts=window.VEYRA_SFS_PARTS||[];
 const filtered=parts.filter(part=>(activePartCategory==="all"||part.category===activePartCategory)&&(!query||[part.name,part.role,part.propellant,part.note,part.availability].join(" ").toLowerCase().includes(query)));
 host.innerHTML=filtered.length?filtered.map(part=>`<article class="part-card">
  <div class="part-topline"><span class="part-category">${escapeText(part.category.toUpperCase())}</span><span class="part-pack">${escapeText(part.availability)}</span></div>
  <h3>${escapeText(part.name)}</h3><p>${escapeText(part.role)} · ${escapeText(part.note)}</p>
  <div class="part-data">
   <div><small>MASS</small><b>${escapeText(part.mass)}</b></div>
   <div><small>THRUST</small><b>${escapeText(part.thrust)}</b></div>
   <div><small>SPECIFIC IMPULSE</small><b>${escapeText(part.isp)}</b></div>
   <div><small>PROPELLANT / CAPACITY</small><b>${escapeText(part.propellant)}</b></div>
  </div></article>`).join(""):`<div class="part-empty">No parts match this search.</div>`;
}
function chooseMission(index){
 missionIndex=Math.max(0,Math.min(missions.length-1,Number(index)||0));targetIndex=0;
 document.querySelectorAll(".assignment").forEach(item=>{const active=Number(item.dataset.mission)===missionIndex;item.classList.toggle("active",active);const flag=item.querySelector("i");if(flag)flag.textContent=active?"SELECTED":"SELECT"});
 $("center-mission").textContent=mission().name.toUpperCase();$("mission-select").value=String(missionIndex);
 hud();
}
function openFlightDeck(){
 reset();document.body.classList.add("flight-active");$("hub-screen").classList.add("hidden");$("overlay").classList.remove("hidden");
}
function returnToSpaceCenter(){
 cancelAnimationFrame(raf);keys.clear();thrusting=false;state="ready";document.body.classList.remove("flight-active");$("overlay").classList.add("hidden");$("hub-screen").classList.remove("hidden");setHubPage("center");draw();
}
function hud(){if(!ship)return;$("fuel").textContent=Math.round(fuel)+"%";$("fuel-meter").style.width=fuel+"%";$("speed").textContent=(Math.hypot(ship.vx,ship.vy)*1000).toFixed(0)+" m/s";$("altitude").textContent=Math.round(Math.max(0,Math.hypot(ship.x-planet.x,ship.y-planet.y)-planet.r))+" km";$("target-progress").textContent="TARGET "+String(Math.min(targetIndex+1,mission().targets.length)).padStart(2,"0")+" / "+String(mission().targets.length).padStart(2,"0");$("target-name").textContent=target()?.label||"ALL TARGETS CLEARED";$("heading").textContent=String(Math.round((ship.angle*180/Math.PI+360)%360)).padStart(3,"0")+"°";$("thrust-state").textContent=thrusting?"ACTIVE":keys.has("ArrowDown")||keys.has("KeyS")?"RETRO":"IDLE";$("range").textContent=target()?Math.round(Math.hypot(ship.x-target().x,ship.y-target().y))+" km":"—";$("elapsed").textContent=String(Math.floor(elapsed/60)).padStart(2,"0")+":"+String(Math.floor(elapsed%60)).padStart(2,"0");$("mission-tag").textContent="MISSION "+String(missionIndex+1).padStart(2,"0")+" · "+mission().tag;$("mission-name").textContent=mission().name.toUpperCase();$("mission-hint").textContent=mission().hint}
function panel(kind){$("overlay").classList.remove("hidden");const m=mission();const copy={ready:["MISSION "+String(missionIndex+1).padStart(2,"0")+" · "+m.tag,"Beyond the<br><em>launch window.</em>",m.brief,"AUTHORIZE LAUNCH"],paused:["FLIGHT CONTROL · HOLD","Flight<br><em>paused.</em>","Your vessel is holding its current trajectory. Resume when ready.","RESUME FLIGHT"],checkpoint:["NAVIGATION · WAYPOINT SECURED","Beacon<br><em>acquired.</em>","Waypoint secured. Recalculate your heading and continue to the next navigation marker.","CONTINUE FLIGHT"],won:["MISSION COMPLETE · FLIGHT LOG SAVED","Mission<br><em>accomplished.</em>","You completed "+m.name+". Flight telemetry has been recorded for this sortie.",missionIndex===missions.length-1?"RETURN TO FLIGHT DECK":"NEXT ASSIGNMENT"],crashed:["FLIGHT TERMINATED · IMPACT","Hull<br><em>integrity lost.</em>","Your vessel entered the planet's collision envelope. Review the approach and try again.","RETRY MISSION"],empty:["FLIGHT TERMINATED · PROPELLANT","Propellant<br><em>depleted.</em>","The main engine can no longer produce thrust. Use shorter burns and coast for longer.","RETRY MISSION"],reserve:["MISSION REQUIREMENT NOT MET","Reserve<br><em>breached.</em>","Beacon reached, but propellant fell below the required "+m.fuelReserve+"% reserve. Try a more efficient transfer.","RETRY MISSION"],speed:["DOCKING ABORTED · EXCESS VELOCITY","Approach<br><em>too fast.</em>","The docking collar requires a relative speed below 35 m/s. Brake earlier and stabilize before final approach.","RETRY MISSION"],alignment:["DOCKING ABORTED · MISALIGNMENT","Port<br><em>not aligned.</em>","Your approach heading does not match the station's docking axis. Rotate into alignment before contact.","RETRY MISSION"]}[kind];$("panel-label").textContent=copy[0];$("panel-title").innerHTML=copy[1];$("panel-message").textContent=copy[2];$("start").innerHTML=copy[3]+" <span>→</span>";$("mission-select").value=String(missionIndex);$("director").textContent=kind==="ready"?"Awaiting launch authorization.":kind==="paused"?"Flight computer on hold.":kind==="checkpoint"?"Waypoint confirmed. Update course.":kind==="won"?"Sortie complete.":kind==="crashed"?"Collision detected.":kind==="empty"?"Main engine offline.":kind==="reserve"?"Propellant reserve below mission threshold.":kind==="speed"?"Relative velocity exceeds docking limit.":"Docking approach vector outside tolerance.";$("flight-state").textContent=kind==="ready"?"SYSTEMS STANDBY":kind==="paused"?"FLIGHT PAUSED":kind==="won"?"MISSION COMPLETE":"FLIGHT SYSTEMS ACTIVE"}
function launch(){try{if(state==="playing")return;if(state==="paused"||state==="checkpoint"){state="playing";$("overlay").classList.add("hidden")}else{if(state==="won"&&missionIndex<missions.length-1)missionIndex++;reset();state="playing";$("overlay").classList.add("hidden")}last=performance.now();$("flight-state").textContent="FLIGHT SYSTEMS ACTIVE";$("director").textContent="Launch authorized. Hold W or ↑ to ignite the engines.";cancelAnimationFrame(raf);draw();raf=requestAnimationFrame(loop)}catch(error){state="ready";$("overlay").classList.remove("hidden");$("director").textContent="Launch sequence error: "+error.message;console.error("Veyra launch sequence failed",error)}}
function pause(){if(state==="playing"){state="paused";cancelAnimationFrame(raf);panel("paused")}else if(state==="paused"){state="playing";$("overlay").classList.add("hidden");last=performance.now();raf=requestAnimationFrame(loop)}}
function finishTarget(){if(mission().fuelReserve&&fuel<mission().fuelReserve){state="reserve";panel("reserve");return}if(mission().speedLimit){const portRadius=station.radius-158*.12/VIEW,svx=-Math.sin(station.angle)*station.omega*portRadius,svy=Math.cos(station.angle)*station.omega*portRadius,relativeSpeed=Math.hypot(ship.vx-svx,ship.vy-svy);if(relativeSpeed>mission().speedLimit/1000){state="speed";panel("speed");return}if(Math.abs(norm(ship.angle-station.angle))>mission().headingTolerance){state="alignment";panel("alignment");return}}
 targetIndex++;if(targetIndex>=mission().targets.length){state="won";panel("won")}else{state="checkpoint";panel("checkpoint")}}
function update(dt){
 elapsed+=dt;
 const left=keys.has("ArrowLeft")||keys.has("KeyA"),right=keys.has("ArrowRight")||keys.has("KeyD"),up=keys.has("ArrowUp")||keys.has("KeyW"),brake=keys.has("ArrowDown")||keys.has("KeyS");
 if(left)ship.angle-=2.25*dt;
 if(right)ship.angle+=2.25*dt;
 thrusting=up&&fuel>0;

 // Build the acceleration from real forces. Gravity remains active while parked.
 const radius=Math.max(planet.r,Math.hypot(ship.x-planet.x,ship.y-planet.y));
 const nx=(ship.x-planet.x)/radius,ny=(ship.y-planet.y)/radius;
 let ax=0,ay=0;
 if(thrusting){
  const engineAccel=THRUST*(1+(100-fuel)*.015);
  ax+=Math.cos(ship.angle)*engineAccel;
  ay+=Math.sin(ship.angle)*engineAccel;
  fuel=Math.max(0,fuel-.28*dt);
  for(let i=0;i<2;i++)particles.push({x:ship.x-Math.cos(ship.angle)*8/VIEW+(Math.random()-.5)*2/VIEW,y:ship.y-Math.sin(ship.angle)*8/VIEW+(Math.random()-.5)*2/VIEW,vx:-Math.cos(ship.angle)*(.03+Math.random()*.03),vy:-Math.sin(ship.angle)*(.03+Math.random()*.03),life:.35+Math.random()*.3});
 }
 if(brake&&fuel>0){
  const speed=Math.hypot(ship.vx,ship.vy);
  if(speed>.00001){ship.vx-=ship.vx/speed*THRUST*.65*dt;ship.vy-=ship.vy/speed*THRUST*.65*dt;fuel=Math.max(0,fuel-.15*dt)}
 }
 const gravity=MU/(radius*radius);
 ax-=nx*gravity;ay-=ny*gravity;
 const altitude=Math.max(0,radius-planet.r),density=Math.exp(-altitude/8.5),speed=Math.hypot(ship.vx,ship.vy),drag=.00012*density*speed*speed;
 if(speed>0){ax-=ship.vx/speed*drag;ay-=ship.vy/speed*drag}

 // A contact constraint supplies the normal force: it cancels only the
 // inward component of acceleration while the vessel is resting on Earth.
 // If thrust makes the net radial acceleration outward, the constraint
 // releases and the vehicle lifts off under the same gravity field.
 const radialAcceleration=ax*nx+ay*ny;
 ship.vx+=ax*dt;ship.vy+=ay*dt;
 if(ship.grounded&&radialAcceleration<=0){
  const radialVelocity=ship.vx*nx+ship.vy*ny;
  ship.vx-=radialVelocity*nx;ship.vy-=radialVelocity*ny;
  ship.x+=ship.vx*dt;ship.y+=ship.vy*dt;
  const nextRadius=Math.max(.000001,Math.hypot(ship.x-planet.x,ship.y-planet.y));
  const nextNx=(ship.x-planet.x)/nextRadius,nextNy=(ship.y-planet.y)/nextRadius;
  const surfaceRadius=planet.r+ship.r;
  ship.x=planet.x+nextNx*surfaceRadius;ship.y=planet.y+nextNy*surfaceRadius;
  const residualRadialVelocity=ship.vx*nextNx+ship.vy*nextNy;
  ship.vx-=residualRadialVelocity*nextNx;ship.vy-=residualRadialVelocity*nextNy;
 }else{
  if(ship.grounded)ship.grounded=false;
  ship.x+=ship.vx*dt;ship.y+=ship.vy*dt;
 }
 station.angle+=station.omega*dt;station.x=Math.cos(station.angle)*station.radius;station.y=Math.sin(station.angle)*station.radius;
 cam.x+=(ship.x-cam.x)*Math.min(1,dt*2.8);cam.y+=(ship.y-cam.y)*Math.min(1,dt*2.8);
 particles=particles.filter(p=>{p.x+=p.vx*dt;p.y+=p.vy*dt;p.life-=dt;return p.life>0});
 if(!ship.grounded&&Math.hypot(ship.x-planet.x,ship.y-planet.y)<planet.r+ship.r){state="crashed";panel("crashed")}else if(fuel<=0&&Math.hypot(ship.vx,ship.vy)<1.2){state="empty";panel("empty")}
 if(missionIndex===0&&state==="playing"){const rr=Math.hypot(ship.x,ship.y),vv=ship.vx*ship.vx+ship.vy*ship.vy,energy=vv/2-MU/rr,hh=ship.x*ship.vy-ship.y*ship.vx;if(energy<0){const aa=-MU/(2*energy),ee=Math.sqrt(Math.max(0,1+2*energy*hh*hh/(MU*MU))),peri=aa*(1-ee),apo=aa*(1+ee);if(peri>planet.r+100&&apo>planet.r+100&&apo<planet.r+2500)finishTarget()}}else{const t=target();if(t&&Math.hypot(ship.x-t.x,ship.y-t.y)<(mission().speedLimit?5:90))finishTarget()}
 hud()
}
function drawPlanet(){
 const blend=surfaceBlend();
 // Space-view Earth: retain a simple 2D planetary disc once the ascent leaves the lower atmosphere.
 if(blend<.999){
  const p={x:W/2+(planet.x-cam.x)*VIEW,y:H/2+(planet.y-cam.y)*VIEW},pr=planet.r*VIEW;
  if(p.x>-pr-200&&p.x<W+pr+200&&p.y>-pr-200&&p.y<H+pr+200){
   ctx.save();ctx.globalAlpha=1-blend;
   const g=ctx.createRadialGradient(p.x-75,p.y-85,15,p.x,p.y,pr*1.4);g.addColorStop(0,"#8ecbd2");g.addColorStop(.32,"#386b9a");g.addColorStop(.7,"#1a315d");g.addColorStop(1,"#070e24");
   ctx.shadowColor="#4f9bd855";ctx.shadowBlur=55;ctx.fillStyle=g;ctx.beginPath();ctx.arc(p.x,p.y,pr,0,Math.PI*2);ctx.fill();ctx.shadowBlur=0;
   ctx.strokeStyle="#6bbcff66";ctx.lineWidth=7;ctx.beginPath();ctx.arc(p.x,p.y,pr+2,0,Math.PI*2);ctx.stroke();
   ctx.restore();
  }
 }
 // Surface-view Earth: side-on sky, distant terrain, green ground and a concrete launch apron.
 if(blend>.001){
  const camera=surfacePoint(cam.x,cam.y),groundY=H*.68+camera.alt*SURFACE_VIEW;
  ctx.save();ctx.globalAlpha=blend;
  const sky=ctx.createLinearGradient(0,0,0,H);sky.addColorStop(0,"#68b5f3");sky.addColorStop(.58,"#91c9f2");sky.addColorStop(1,"#c7e5f5");ctx.fillStyle=sky;ctx.fillRect(0,0,W,H);
  const glow=ctx.createRadialGradient(W*.78,H*.28,5,W*.78,H*.28,Math.max(W,H)*.58);glow.addColorStop(0,"#fff4cc55");glow.addColorStop(1,"#fff4cc00");ctx.fillStyle=glow;ctx.fillRect(0,0,W,H);
  // Soft, layered clouds provide parallax cues during the lower-atmosphere climb.
  const cloudOffset=((camera.x*.0007)%1)*W;
  for(let i=0;i<5;i++){const cx=((i*W*.29-cloudOffset+W*2)%(W*1.5))-W*.15,cy=H*(.18+(i%3)*.105);ctx.fillStyle="#ffffff35";ctx.beginPath();ctx.ellipse(cx,cy,58,13,0,0,Math.PI*2);ctx.ellipse(cx-28,cy+2,28,10,0,0,Math.PI*2);ctx.ellipse(cx+27,cy+1,34,11,0,0,Math.PI*2);ctx.fill()}
  if(groundY<H+120){
   // Distant low hills sit behind the flat local launch terrain.
   ctx.fillStyle="#6eaa80";ctx.beginPath();ctx.moveTo(0,groundY);ctx.quadraticCurveTo(W*.16,groundY-18,W*.32,groundY-3);ctx.quadraticCurveTo(W*.55,groundY-28,W*.72,groundY-4);ctx.quadraticCurveTo(W*.88,groundY-22,W,groundY-2);ctx.lineTo(W,H+2);ctx.lineTo(0,H+2);ctx.closePath();ctx.fill();
   const land=ctx.createLinearGradient(0,groundY,0,H);land.addColorStop(0,"#57966b");land.addColorStop(1,"#254d42");ctx.fillStyle=land;ctx.fillRect(0,groundY,W,Math.max(0,H-groundY));
   ctx.strokeStyle="#b8d6a5";ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(0,groundY);ctx.lineTo(W,groundY);ctx.stroke();
   const localPadX=W/2+(0-camera.x)*SURFACE_VIEW;
   if(localPadX>-240&&localPadX<W+240){
    ctx.fillStyle="#697783";ctx.fillRect(localPadX-115,groundY-7,230,11);ctx.fillStyle="#a8b3bd";ctx.fillRect(localPadX-115,groundY-7,230,2);
    ctx.fillStyle="#435463";ctx.fillRect(localPadX-85,groundY+4,170,5);
    // Launch tower and swing arm.
    ctx.strokeStyle="#788b99";ctx.lineWidth=3;ctx.beginPath();ctx.moveTo(localPadX+54,groundY-8);ctx.lineTo(localPadX+54,groundY-98);ctx.moveTo(localPadX+40,groundY-8);ctx.lineTo(localPadX+40,groundY-98);ctx.moveTo(localPadX+40,groundY-98);ctx.lineTo(localPadX+54,groundY-98);ctx.moveTo(localPadX+40,groundY-72);ctx.lineTo(localPadX+16,groundY-72);ctx.moveTo(localPadX+54,groundY-54);ctx.lineTo(localPadX+73,groundY-54);ctx.stroke();
    ctx.strokeStyle="#c2d0d8";ctx.lineWidth=1;for(let yy=groundY-88;yy<groundY-12;yy+=18){ctx.beginPath();ctx.moveTo(localPadX+40,yy);ctx.lineTo(localPadX+54,yy+18);ctx.moveTo(localPadX+54,yy);ctx.lineTo(localPadX+40,yy+18);ctx.stroke()}
   }
  }
  ctx.restore();
 }
}
function drawStation(){const p=screen(station.x,station.y);if(p.x<-600||p.x>W+600||p.y<-400||p.y>H+400)return;ctx.save();ctx.translate(p.x,p.y);ctx.rotate(station.angle);ctx.scale(.12,.12);ctx.shadowColor="#7bd7ed66";ctx.shadowBlur=20;
 // solar wings and panel cells
 for(const side of [-1,1]){ctx.fillStyle="#162f51";ctx.strokeStyle="#82a8ca";ctx.lineWidth=2;ctx.fillRect(-35,side*48-8,250,16);ctx.strokeRect(-35,side*48-8,250,16);for(let x=-25;x<210;x+=24){ctx.fillStyle="#24527c";ctx.fillRect(x,side*48-6,20,12);ctx.strokeStyle="#5b9bc2";ctx.lineWidth=.6;ctx.strokeRect(x,side*48-6,20,12)}}
 // central truss
 ctx.fillStyle="#aabbd0";ctx.fillRect(-105,-7,225,14);ctx.fillStyle="#526b89";ctx.fillRect(-90,-18,180,36);ctx.strokeStyle="#c6d8e8";ctx.lineWidth=2;ctx.strokeRect(-90,-18,180,36);
 // habitation modules
 const module=(x,y,w,h)=>{ctx.fillStyle="#9aafc3";ctx.fillRect(x,y,w,h);ctx.fillStyle="#536b88";ctx.fillRect(x+4,y+4,w-8,h-8);ctx.fillStyle="#9fe5e4";for(let k=0;k<3;k++)ctx.fillRect(x+9+k*13,y+8,7,5);ctx.strokeStyle="#d8e8f3";ctx.strokeRect(x,y,w,h)};
 module(-68,-42,72,24);module(-68,18,72,24);module(20,-30,70,60);
 // docking collar on left end, facing approaching vessel
 ctx.fillStyle="#b9cbd9";ctx.fillRect(-145,-18,45,36);ctx.fillStyle="#1c3d5a";ctx.fillRect(-153,-13,12,26);ctx.strokeStyle="#9df1e9";ctx.lineWidth=3;ctx.beginPath();ctx.arc(-158,0,16,-Math.PI/2,Math.PI/2);ctx.stroke();ctx.fillStyle="#9df1e9";ctx.beginPath();ctx.arc(-158,0,4,0,Math.PI*2);ctx.fill();
 // antenna and radiator details
 ctx.strokeStyle="#b3c8db";ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(50,-30);ctx.lineTo(72,-68);ctx.lineTo(92,-68);ctx.moveTo(50,30);ctx.lineTo(72,68);ctx.lineTo(92,68);ctx.stroke();ctx.fillStyle="#6e8ca8";ctx.fillRect(88,-73,20,10);ctx.fillRect(88,63,20,10);ctx.restore();
 const port=screen(station.x-Math.cos(station.angle)*158*.12/VIEW,station.y-Math.sin(station.angle)*158*.12/VIEW);ctx.strokeStyle="#8fece3";ctx.setLineDash([5,7]);ctx.lineWidth=1;ctx.beginPath();ctx.arc(port.x,port.y,52,0,Math.PI*2);ctx.stroke();ctx.setLineDash([]);ctx.fillStyle="#b8fff4";ctx.font="9px system-ui";ctx.fillText("VEYRA ORBITAL RESEARCH STATION",p.x-100,p.y-90);ctx.fillStyle="#8fece3";ctx.fillText("DOCKING COLLAR",port.x-42,port.y+72)}
function drawTarget(){mission().targets.forEach((t,i)=>{if(i<targetIndex)return;const p=screen(t.x,t.y),active=i===targetIndex;ctx.save();ctx.strokeStyle=active?"#8ff5e6":"#7e9bc4";ctx.fillStyle=active?"#8ff5e61c":"#7e9bc411";ctx.shadowColor=active?"#8ff5e6":"#7e9bc4";ctx.shadowBlur=active?22:8;ctx.lineWidth=active?2:1;ctx.beginPath();ctx.arc(p.x,p.y,active?28:18,0,Math.PI*2);ctx.fill();ctx.stroke();ctx.beginPath();ctx.moveTo(p.x-40,p.y);ctx.lineTo(p.x+40,p.y);ctx.moveTo(p.x,p.y-40);ctx.lineTo(p.x,p.y+40);ctx.stroke();ctx.restore();ctx.fillStyle="#c7fff7";ctx.font="9px system-ui";ctx.fillText(t.label,p.x-45,p.y-40)})}
function drawShip(){const p=screen(ship.x,ship.y),rad=Math.hypot(ship.x,ship.y),alt=Math.max(0,rad-planet.r),surface=surfaceBlend(),lift=(1-surface)*Math.max(0,2.1-alt*.04);p.x+=ship.x/rad*lift;p.y+=ship.y/rad*lift-5*surface;particles.forEach(q=>{const z=screen(q.x,q.y);ctx.globalAlpha=Math.max(0,q.life*2);ctx.fillStyle="#ffb66d";ctx.fillRect(z.x,z.y,2,2)});ctx.globalAlpha=1;ctx.save();ctx.translate(p.x,p.y);ctx.rotate(ship.angle);ctx.scale(.45,.45);if(thrusting){const f=ctx.createLinearGradient(-10,0,-45,0);f.addColorStop(0,"#fff2b1");f.addColorStop(.4,"#ff9b55");f.addColorStop(1,"#ff6b4b00");ctx.fillStyle=f;ctx.beginPath();ctx.moveTo(-8,-5);ctx.lineTo(-42,0);ctx.lineTo(-8,5);ctx.fill()}ctx.shadowColor="#a3e8ff";ctx.shadowBlur=12;ctx.fillStyle="#e8f4ff";ctx.strokeStyle="#7ce5df";ctx.lineWidth=1.5;ctx.beginPath();ctx.moveTo(19,0);ctx.lineTo(-10,-10);ctx.lineTo(-7,0);ctx.lineTo(-10,10);ctx.closePath();ctx.fill();ctx.stroke();ctx.fillStyle="#31577a";ctx.fillRect(-7,-3,10,6);ctx.restore();ctx.strokeStyle="#8cece2";ctx.globalAlpha=.4;ctx.beginPath();ctx.moveTo(p.x,p.y);ctx.lineTo(p.x+ship.vx*3,p.y+ship.vy*3);ctx.stroke();ctx.globalAlpha=1}
function drawRadar(){const w=radar.width,h=radar.height,cx=w/2,cy=h/2;rctx.clearRect(0,0,w,h);rctx.strokeStyle="#42617d88";rctx.lineWidth=1;for(let r=25;r<=80;r+=25){rctx.beginPath();rctx.arc(cx,cy,r,0,6.28);rctx.stroke()}rctx.beginPath();rctx.moveTo(cx,8);rctx.lineTo(cx,h-8);rctx.moveTo(8,cy);rctx.lineTo(w-8,cy);rctx.stroke();rctx.fillStyle="#8fe9df";rctx.beginPath();rctx.arc(cx,cy,3,0,6.28);rctx.fill();const t=target();if(t){const dx=(t.x-ship.x)*VIEW,dy=(t.y-ship.y)*VIEW,scale= Math.max(1,Math.hypot(dx,dy)/70);rctx.fillStyle="#9fffee";rctx.beginPath();rctx.arc(cx+dx/scale,cy+dy/scale,3,0,6.28);rctx.fill()}const pdx=(planet.x-ship.x)*VIEW,pdy=(planet.y-ship.y)*VIEW,ps=Math.max(1,Math.hypot(pdx,pdy)/70);rctx.fillStyle="#7897ca";rctx.beginPath();rctx.arc(cx+pdx/ps,cy+pdy/ps,4,0,6.28);rctx.fill();if(missionIndex===3){const sx=(station.x-ship.x)*VIEW,sy=(station.y-ship.y)*VIEW,ss=Math.max(1,Math.hypot(sx,sy)/70);rctx.fillStyle="#e8c88c";rctx.fillRect(cx+sx/ss-3,cy+sy/ss-3,6,6)}}
function draw(){if(!ctx||!ship)return;ctx.clearRect(0,0,W,H);const surface=surfaceBlend(),bg=ctx.createRadialGradient(W*.5,H*.5,20,W*.5,H*.5,Math.max(W,H)*.8);bg.addColorStop(0,"#0a1730");bg.addColorStop(.55,"#050c1d");bg.addColorStop(1,"#02040d");ctx.fillStyle=bg;ctx.fillRect(0,0,W,H);
 ctx.globalAlpha=1-surface;nebula.forEach(n=>{const p=screen(n.x,n.y);const g=ctx.createRadialGradient(p.x,p.y,0,p.x,p.y,n.r);g.addColorStop(0,"hsla("+n.h+",65%,55%,"+n.a+")");g.addColorStop(1,"hsla("+n.h+",65%,35%,0)");ctx.fillStyle=g;ctx.fillRect(p.x-n.r,p.y-n.r,n.r*2,n.r*2)});
 stars.forEach(s=>{const x=W/2+(s.x-cam.x*s.depth)*VIEW,y=H/2+(s.y-cam.y*s.depth)*VIEW;if(x<0||x>W||y<0||y>H)return;ctx.globalAlpha=(1-surface)*s.alpha*(.75+.25*Math.sin(elapsed*1.5+s.phase));ctx.fillStyle=s.size>1.3?"#d5f0ff":"#9fb8d9";ctx.fillRect(x,y,s.size,s.size)});ctx.globalAlpha=1;
 drawPlanet();if(missionIndex===3)drawStation();drawTarget();drawShip();drawRadar()}
function loop(now){if(state!=="playing")return;const dt=Math.min((now-last)/1000,.035);last=now;update(dt);draw();if(state==="playing")raf=requestAnimationFrame(loop)}
async function toggleCanvasFullscreen(){try{if(document.fullscreenElement===canvas)await document.exitFullscreen();else if(canvas.requestFullscreen)await canvas.requestFullscreen({navigationUI:"hide"})}catch(err){$("director").textContent="Canvas fullscreen is unavailable in this browser."}}$("canvas-fullscreen").addEventListener("click",toggleCanvasFullscreen);document.addEventListener("fullscreenchange",resize);window.addEventListener("keydown",e=>{if(e.code==="F11"){e.preventDefault();toggleCanvasFullscreen();return}if(["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","Space"].includes(e.code))e.preventDefault();keys.add(e.code);if(e.code==="KeyP"||e.code==="Escape")pause()});window.addEventListener("keyup",e=>keys.delete(e.code));window.addEventListener("blur",()=>keys.clear());window.addEventListener("resize",resize);
document.querySelectorAll("[data-key]").forEach(btn=>{const code={left:"ArrowLeft",right:"ArrowRight",thrust:"ArrowUp",brake:"ArrowDown"}[btn.dataset.key];btn.addEventListener("pointerdown",e=>{e.preventDefault();btn.setPointerCapture(e.pointerId);keys.add(code)});const up=e=>{e.preventDefault();keys.delete(code)};btn.addEventListener("pointerup",up);btn.addEventListener("pointercancel",up);btn.addEventListener("lostpointercapture",()=>keys.delete(code))});
$("mission-select").addEventListener("change",e=>{missionIndex=Number(e.target.value);reset()});
document.addEventListener("click",e=>{
 const nav=e.target.closest("[data-hub-page]");if(nav){e.preventDefault();setHubPage(nav.dataset.hubPage);return}
 const category=e.target.closest("[data-part-category]");if(category){activePartCategory=category.dataset.partCategory;document.querySelectorAll("[data-part-category]").forEach(b=>b.classList.toggle("active",b===category));renderParts();return}
 const assignment=e.target.closest("[data-mission]");if(assignment){chooseMission(assignment.dataset.mission);return}
 const launchButton=e.target.closest("#start");if(launchButton){e.preventDefault();launch()}
},true);
$("part-search").addEventListener("input",renderParts);
$("enter-space-center").addEventListener("click",()=>setHubPage("center"));
$("hub-launch").addEventListener("click",openFlightDeck);
$("return-hub").addEventListener("click",returnToSpaceCenter);
$("hub-exit").addEventListener("click",()=>{window.location.href="/"});
$("pause").addEventListener("click",pause);
resize();reset();$("overlay").classList.add("hidden");$("hub-screen").classList.remove("hidden");document.body.classList.remove("flight-active");setHubPage("title");
})();