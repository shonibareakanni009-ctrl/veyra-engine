(()=>{"use strict";
const canvas=document.getElementById("space"),ctx=canvas.getContext("2d"),$=id=>document.getElementById(id),W=1000,H=600,keys=new Set();
const planet={x:0,y:0,r:118,mass:185000};
const missions=[
 {name:"First Flight",tag:"ORBITAL TRAINING",brief:"Learn the basics of thrust and gravity. Reach the orbital beacon to complete your first flight.",targets:[{x:360,y:-440,label:"ORBITAL BEACON"}]},
 {name:"Beacon Circuit",tag:"WAYPOINT NAVIGATION",brief:"Visit three navigation beacons in the correct order. Keep your momentum under control as you move around the planet.",targets:[{x:300,y:-420,label:"WAYPOINT ALPHA"},{x:560,y:-260,label:"WAYPOINT BETA"},{x:-420,y:-430,label:"WAYPOINT GAMMA"}]},
 {name:"Fuel Discipline",tag:"FUEL MANAGEMENT",brief:"Reach the remote beacon while conserving propellant. You must arrive with at least 45% fuel remaining.",fuelReserve:45,targets:[{x:-470,y:-500,label:"REMOTE BEACON"}]},
 {name:"Precision Docking",tag:"LOW-SPEED APPROACH",brief:"Approach the orbital station carefully. Reach the docking beacon at a speed below 35 units.",speedLimit:35,targets:[{x:80,y:-610,label:"DOCKING STATION"}]}
];
let ship,cam,stars=[],state="ready",last=0,raf=0,fuel=100,elapsed=0,missionIndex=0,targetIndex=0;
const G=.000085;
const mission=()=>missions[missionIndex],target=()=>mission().targets[targetIndex];
function reset(){ship={x:0,y:-165,vx:0,vy:-24,angle:-Math.PI/2,r:13};cam={x:0,y:-165};fuel=100;elapsed=0;targetIndex=0;state="ready";stars=Array.from({length:260},()=>({x:(Math.random()-.5)*2600,y:(Math.random()-.5)*2200,s:Math.random()*1.7+.3,a:Math.random()*.6+.25}));hud();draw()}
function hud(){$("fuel").textContent=Math.round(fuel)+"%";$("speed").textContent=Math.round(Math.hypot(ship.vx,ship.vy)*10);$("altitude").textContent=Math.max(0,Math.round(Math.hypot(ship.x,ship.y)-planet.r))+" u";$("target-progress").textContent=Math.min(targetIndex+1,mission().targets.length)+" / "+mission().targets.length}
function panel(kind){
 $("overlay").classList.remove("hidden");
 const m=mission(),t=target();
 const data={
 ready:[m.name,m.brief,"Launch mission →"],
 paused:["Flight paused","Your spacecraft is holding its current state.","Resume flight →"],
 checkpoint:["Waypoint reached",targetIndex+" of "+m.targets.length+" navigation targets complete. Continue to "+(t?.label||"the final target")+".","Continue flight →"],
 won:["Mission complete!",m.name+" completed. You have cleared all "+m.targets.length+" target"+(m.targets.length===1?"":"s")+".",missionIndex===missions.length-1?"Campaign complete · Fly again →":"Next mission →"],
 crashed:["Mission failed","Your spacecraft collided with the planet. Adjust your approach and try again.","Retry mission →"],
 empty:["Fuel depleted","The engine is out of fuel before reaching the target. Use shorter thrust bursts and plan your route.","Retry mission →"],
 reserve:["Fuel reserve missed","You reached the beacon, but used too much fuel. Finish with at least "+m.fuelReserve+"% remaining.","Retry mission →"],
 speed:["Approach too fast","The station requires a docking speed below "+m.speedLimit+" units. Brake before entering the beacon.","Retry mission →"]
 }[kind];
 $("mission-label").textContent="MISSION "+String(missionIndex+1).padStart(2,"0")+" · "+m.tag;
 $("title").textContent=data[0];$("message").textContent=data[1];$("start").textContent=data[2];
}
function start(){
 if(state==="won"){missionIndex=missionIndex===missions.length-1?0:missionIndex+1;reset()}
 else if(["ready","crashed","empty","reserve","speed"].includes(state))reset();
 state="playing";$("overlay").classList.add("hidden");last=performance.now();cancelAnimationFrame(raf);raf=requestAnimationFrame(loop)
}
function pause(){if(state==="playing"){state="paused";cancelAnimationFrame(raf);panel("paused")}else if(state==="paused")start()}
function completeTarget(){
 if(mission().fuelReserve&&fuel<mission().fuelReserve){state="reserve";panel("reserve");return}
 if(mission().speedLimit&&Math.hypot(ship.vx,ship.vy)*10>=mission().speedLimit){state="speed";panel("speed");return}
 targetIndex++;
 if(targetIndex>=mission().targets.length){state="won";panel("won")}
 else panel("checkpoint");
}
function update(dt){
 elapsed+=dt;const left=keys.has("ArrowLeft")||keys.has("KeyA"),right=keys.has("ArrowRight")||keys.has("KeyD"),thrust=keys.has("ArrowUp")||keys.has("KeyW"),brake=keys.has("ArrowDown")||keys.has("KeyS");
 if(left)ship.angle-=2.7*dt;if(right)ship.angle+=2.7*dt;
 if(thrust&&fuel>0){ship.vx+=Math.cos(ship.angle)*125*dt;ship.vy+=Math.sin(ship.angle)*125*dt;fuel=Math.max(0,fuel-7.5*dt)}
 if(brake){ship.vx*=Math.pow(.12,dt);ship.vy*=Math.pow(.12,dt)}
 const dist=Math.max(35,Math.hypot(ship.x-planet.x,ship.y-planet.y)),a=G*planet.mass/(dist*dist),dx=(planet.x-ship.x)/dist,dy=(planet.y-ship.y)/dist;
 ship.vx+=dx*a*dt;ship.vy+=dy*a*dt;ship.x+=ship.vx*dt;ship.y+=ship.vy*dt;
 cam.x+=(ship.x-cam.x)*Math.min(1,dt*4);cam.y+=(ship.y-cam.y)*Math.min(1,dt*4);
 if(dist<planet.r+ship.r){state="crashed";panel("crashed")}
 else if(fuel<=0&&thrust){fuel=0}
 const t=target();if(t&&Math.hypot(ship.x-t.x,ship.y-t.y)<30+ship.r)completeTarget();
 if(fuel<=0&&Math.hypot(ship.vx,ship.vy)<2&&state==="playing"){state="empty";panel("empty")}
 hud()
}
function screen(x,y){return{x:W/2+(x-cam.x),y:H/2+(y-cam.y)}}
function draw(){
 ctx.fillStyle="#050916";ctx.fillRect(0,0,W,H);
 for(const s of stars){let p=screen(s.x,s.y);if(p.x>-5&&p.x<W+5&&p.y>-5&&p.y<H+5){ctx.globalAlpha=s.a;ctx.fillStyle="#d8eaff";ctx.fillRect(p.x,p.y,s.s,s.s)}}ctx.globalAlpha=1;
 let p=screen(planet.x,planet.y),g=ctx.createRadialGradient(p.x-35,p.y-42,10,p.x,p.y,planet.r*1.4);g.addColorStop(0,"#7bb7d1");g.addColorStop(.45,"#315e91");g.addColorStop(1,"#101b42");ctx.fillStyle=g;ctx.beginPath();ctx.arc(p.x,p.y,planet.r,0,Math.PI*2);ctx.fill();ctx.strokeStyle="#8cc8e455";ctx.lineWidth=5;ctx.beginPath();ctx.ellipse(p.x,p.y,planet.r+13,planet.r*.35,-.25,0,Math.PI*2);ctx.stroke();
 mission().targets.forEach((point,i)=>{if(i<targetIndex)return;let b=screen(point.x,point.y),active=i===targetIndex;ctx.save();ctx.shadowColor=active?"#8fffee":"#799bdb";ctx.shadowBlur=active?24:10;ctx.strokeStyle=active?"#a1fff0":"#8ba9db";ctx.lineWidth=active?4:2;ctx.beginPath();ctx.arc(b.x,b.y,active?23:16,0,Math.PI*2);ctx.stroke();ctx.fillStyle=active?"#a1fff044":"#7899d522";ctx.fill();ctx.restore();ctx.fillStyle="#cffff8";ctx.font="12px system-ui";ctx.fillText(point.label,b.x-48,b.y-34)});
 let s=screen(ship.x,ship.y);ctx.save();ctx.translate(s.x,s.y);ctx.rotate(ship.angle);if(keys.has("ArrowUp")||keys.has("KeyW")){ctx.fillStyle="#ffad64";ctx.beginPath();ctx.moveTo(-10,-6);ctx.lineTo(-27,0);ctx.lineTo(-10,6);ctx.fill()}ctx.fillStyle="#e5f2ff";ctx.strokeStyle="#8fe7e0";ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(17,0);ctx.lineTo(-11,-10);ctx.lineTo(-7,0);ctx.lineTo(-11,10);ctx.closePath();ctx.fill();ctx.stroke();ctx.fillStyle="#6b9cc8";ctx.fillRect(-8,-3,8,6);ctx.restore();
 ctx.fillStyle="#c8d9f0";ctx.font="12px system-ui";ctx.fillText("MISSION "+String(missionIndex+1).padStart(2,"0")+": "+mission().name.toUpperCase(),18,74);ctx.fillStyle="#8498b7";ctx.fillText("TARGET "+(targetIndex+1)+" OF "+mission().targets.length+" · "+(target()?.label||"COMPLETE"),18,94)
}
function loop(now){if(state!=="playing")return;const dt=Math.min((now-last)/1000,.04);last=now;update(dt);draw();if(state==="playing")raf=requestAnimationFrame(loop)}
window.addEventListener("keydown",e=>{if(["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","Space"].includes(e.code))e.preventDefault();keys.add(e.code);if(e.code==="KeyP"||e.code==="Escape")pause()});
window.addEventListener("keyup",e=>keys.delete(e.code));window.addEventListener("blur",()=>keys.clear());
document.querySelectorAll("[data-key]").forEach(btn=>{let code={left:"ArrowLeft",right:"ArrowRight",thrust:"ArrowUp",brake:"ArrowDown"}[btn.dataset.key];btn.addEventListener("pointerdown",e=>{e.preventDefault();btn.setPointerCapture(e.pointerId);keys.add(code)});const release=e=>{e.preventDefault();keys.delete(code)};btn.addEventListener("pointerup",release);btn.addEventListener("pointercancel",release);btn.addEventListener("lostpointercapture",()=>keys.delete(code))});
$("mission-select").addEventListener("change",e=>{missionIndex=Number(e.target.value);reset();panel("ready")});
$("start").addEventListener("click",start);$("pause").addEventListener("click",pause);$("reset").addEventListener("click",()=>{reset();start()});
reset();$("mission-select").value=String(missionIndex);panel("ready");
})();