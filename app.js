"use strict";
const $=(s,c=document)=>c.querySelector(s),$$=(s,c=document)=>[...c.querySelectorAll(s)];
$("#year").textContent=new Date().getFullYear();
const reduced=matchMedia("(prefers-reduced-motion: reduce)").matches;
const agents=[["ui-agent","#FF1E1E"],["css-bot","#22d3ee"],["copy-ai","#facc15"],["grid-01","#a3e635"],["motion","#a78bfa"],["layout","#f472b6"],["type-bot","#fb923c"],["deploy","#ffffff"],["wireframe","#38bdf8"],["content","#f87171"],["style-ai","#c084fc"],["qa-bot","#34d399"],["hero-01","#fbbf24"],["nav-bot","#60a5fa"],["orbit","#e879f9"],["ship-it","#4ade80"]];
function makeAgent([name,color],cls="agent"){
 const el=document.createElement("span");el.className=cls;
 el.innerHTML=`<i style="background:${color}"></i><b style="background:${color}">${name}</b>`;return el;
}
function burst(){
 const splash=$("#splash"),box=$("#burst");if(!splash||reduced)return;
 splash.classList.remove("done");box.innerHTML="";
 agents.forEach((a,i)=>{
  const el=makeAgent(a);box.appendChild(el);
  const ang=i/agents.length*Math.PI*2,dist=Math.min(innerWidth,innerHeight)*(.28+Math.random()*.24);
  setTimeout(()=>{el.style.transform=`translate(calc(-50% + ${Math.cos(ang)*dist}px),calc(-50% + ${Math.sin(ang)*dist*.72}px)) rotate(${Math.random()*40-20}deg)`},600+i*45);
 });
 setTimeout(()=>splash.classList.add("done"),2200);
}
burst();$("#replay").addEventListener("click",()=>{scrollTo({top:0,behavior:"smooth"});setTimeout(burst,450)});
// Ambient patrol cursors in hero
const patrol=$("#patrol");
if(patrol&&!reduced)agents.slice(0,8).forEach((a,i)=>{
 const el=makeAgent(a,"agent patrol-agent");patrol.appendChild(el);
 const move=()=>{el.style.left=(4+Math.random()*88)+"%";el.style.top=(10+Math.random()*76)+"%"};
 move();setInterval(move,3400+i*420);
});
// AgentBuildBox wireframe reveal
function handles(el){["0 0","100% 0","0 100%","100% 100%"].forEach(p=>{const h=document.createElement("i");h.className="handle";const[x,y]=p.split(" ");h.style.left=`calc(${x} - 2px)`;h.style.top=`calc(${y} - 2px)`;el.appendChild(h)})}
const io=new IntersectionObserver(es=>es.forEach((e,i)=>{
 if(!e.isIntersecting)return;io.unobserve(e.target);
 setTimeout(()=>{e.target.classList.add("building");handles(e.target);
  setTimeout(()=>{e.target.classList.add("built");setTimeout(()=>{e.target.classList.remove("building");e.target.querySelectorAll(".handle").forEach(h=>h.remove())},650)},720);
 },i*180);
}),{threshold:.18,rootMargin:"0px 0px -6% 0px"});
$$(".build-box").forEach(el=>reduced?el.classList.add("built"):io.observe(el));
// Count-ups
function count(el,target,suffix=""){if(reduced){el.textContent=target+suffix;return}const t0=performance.now();
 (function tick(t){const p=Math.min(1,(t-t0)/1400);el.textContent=Math.round(target*(1-Math.pow(1-p,3)))+suffix;if(p<1)requestAnimationFrame(tick)})(t0)}
setTimeout(()=>$$("[data-count]").forEach(el=>count(el,+el.dataset.count,"+")),2350);
const big=$("#bigCount");
new IntersectionObserver((es,o)=>es.forEach(e=>{if(e.isIntersecting){count(big,94,"%");o.disconnect()}}),{threshold:.4}).observe(big);
// Copy phone toast
$("#copyPhone").addEventListener("click",async()=>{try{await navigator.clipboard.writeText("+919799211121");$("#toast").textContent="COPIED!"}catch{$("#toast").textContent="+91 97992 11121"}setTimeout(()=>$("#toast").textContent="",2200)});
// Orbital cursor ring
const orbit=$("#orbit");
if(orbit){
 const els=agents.map(a=>{const el=makeAgent(a);orbit.appendChild(el);return el});
 let scatter=0;orbit.addEventListener("pointerenter",()=>scatter=46);orbit.addEventListener("pointerleave",()=>scatter=0);
 (function spin(t){const r=Math.min(orbit.clientWidth,orbit.clientHeight)*.36+scatter;
  els.forEach((el,i)=>{const a=t/2600+i/els.length*Math.PI*2;
   el.style.transform=`translate(calc(-50% + ${Math.cos(a)*r}px),calc(-50% + ${Math.sin(a)*r*.82}px))`});
  requestAnimationFrame(spin)})(0);
}
if("serviceWorker" in navigator&&location.protocol.startsWith("http"))navigator.serviceWorker.register("service-worker.js").catch(()=>{});
