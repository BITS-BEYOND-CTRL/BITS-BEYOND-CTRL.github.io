"use strict";
const $=(s,c=document)=>c.querySelector(s),$$=(s,c=document)=>[...c.querySelectorAll(s)];
$("#year").textContent=new Date().getFullYear();
const reduced=false; // Ak explicitly wants full motion on his iPhone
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

// v8.1 motion upgrades
(function(){
 if(reduced){document.body.classList.add("assembled");return}
 // Split giant letters for mask rise
 const giant=$(".giant");
 if(giant)giant.innerHTML=[...giant.textContent].map((c,i)=>`<span class="gl" style="animation-delay:${i*.07}s">${c}</span>`).join("");
 // Scroll lock during splash, assemble hero after
 document.body.classList.add("locked");
 setTimeout(()=>{document.body.classList.remove("locked");document.body.classList.add("assembled")},2200);
 const replay=$("#replay");
 if(replay)replay.addEventListener("click",()=>{document.body.classList.remove("assembled");document.body.classList.add("locked");
  setTimeout(()=>{document.body.classList.remove("locked");document.body.classList.add("assembled")},2650)});
 // Mouse parallax with damped rAF interpolation
 let tx=0,ty=0,cx=0,cy=0;
 addEventListener("pointermove",e=>{if(e.pointerType!=="mouse")return;
  tx=(e.clientX/innerWidth-.5)*2;ty=(e.clientY/innerHeight-.5)*2},{passive:true});
 (function par(){cx+=(tx-cx)*.06;cy+=(ty-cy)*.06;
  if(giant)giant.style.translate=`${cx*12}px ${cy*8}px`;
  const p=$(".portrait");if(p)p.style.translate=`${cx*-6}px ${cy*-4}px`;
  requestAnimationFrame(par)})();
 // Progress bar under big counter
 const sticky=$(".sticky");
 if(sticky){const track=document.createElement("div");track.className="progress-track";
  track.innerHTML='<div class="progress-bar"></div>';sticky.appendChild(track);
  new IntersectionObserver((es,o)=>es.forEach(e=>{if(e.isIntersecting){$(".progress-bar").classList.add("go");o.disconnect()}}),{threshold:.4}).observe(sticky);}
 // Counter-rotate orbital cursors so arrows point inward
 const orbitEl=$("#orbit");
 if(orbitEl)setInterval(()=>{const els=$$(".agent",orbitEl);const t=performance.now();
  els.forEach((el,i)=>{const a=t/2600+i/els.length*Math.PI*2;
   el.style.setProperty("--counter",(-a*180/Math.PI-90)+"deg")})},50);
})();

// v9 Three.js 3D + GSAP
(function(){
 // Cursor glow follows pointer (touch too)
 const glow=$(".cursor-glow");
 addEventListener("pointermove",e=>{if(glow){glow.style.left=e.clientX+"px";glow.style.top=e.clientY+"px"}},{passive:true});
 // 3D tilt cards
 $$(".principle,.tool,.project").forEach(card=>{
  card.addEventListener("pointermove",e=>{const r=card.getBoundingClientRect();
   const x=(e.clientX-r.left)/r.width-.5,y=(e.clientY-r.top)/r.height-.5;
   card.style.transform=`perspective(900px) rotateY(${x*10}deg) rotateX(${-y*10}deg) translateY(-4px)`});
  card.addEventListener("pointerleave",()=>card.style.transform="");
 });
 // GSAP scroll choreography
 if(window.gsap&&window.ScrollTrigger){gsap.registerPlugin(ScrollTrigger);
  $$(".section h2,.banner h2").forEach(h=>gsap.from(h,{x:-70,opacity:0,duration:1,ease:"power3.out",
   scrollTrigger:{trigger:h,start:"top 85%"}}));
  gsap.to(".giant",{yPercent:18,ease:"none",scrollTrigger:{trigger:".hero",start:"top top",end:"bottom top",scrub:true}});
 }
 // Three.js scene
 const canvas=$("#webgl");if(!canvas||!window.THREE)return;
 const renderer=new THREE.WebGLRenderer({canvas,alpha:true,antialias:true});
 renderer.setPixelRatio(Math.min(devicePixelRatio,innerWidth<640?1:1.75));
 const scene=new THREE.Scene();
 const camera=new THREE.PerspectiveCamera(55,1,.1,100);camera.position.z=9;
 const knot=new THREE.Mesh(new THREE.TorusKnotGeometry(2.35,.62,220,28),
  new THREE.MeshStandardMaterial({color:0xff1e1e,roughness:.22,metalness:.75,wireframe:true,transparent:true,opacity:.5}));
 knot.position.set(2.6,.4,-1);scene.add(knot);
 const core=new THREE.Mesh(new THREE.IcosahedronGeometry(1.15,1),
  new THREE.MeshStandardMaterial({color:0xffffff,roughness:.15,metalness:.9,flatShading:true,transparent:true,opacity:.9}));
 core.position.copy(knot.position);scene.add(core);
 const N=1400,pos=new Float32Array(N*3);
 for(let i=0;i<N;i++){pos[i*3]=(Math.random()-.5)*24;pos[i*3+1]=(Math.random()-.5)*14;pos[i*3+2]=(Math.random()-.5)*10-2}
 const pg=new THREE.BufferGeometry();pg.setAttribute("position",new THREE.BufferAttribute(pos,3));
 const stars=new THREE.Points(pg,new THREE.PointsMaterial({color:0xff6b5e,size:.045,transparent:true,opacity:.85}));
 scene.add(stars);
 scene.add(new THREE.AmbientLight(0xffffff,.55));
 const light=new THREE.PointLight(0xff1e1e,90);light.position.set(5,4,6);scene.add(light);
 const light2=new THREE.PointLight(0x38bdf8,45);light2.position.set(-6,-3,5);scene.add(light2);
 let mx=0,my=0,tx2=0,ty2=0;
 addEventListener("pointermove",e=>{tx2=(e.clientX/innerWidth-.5)*2;ty2=(e.clientY/innerHeight-.5)*2},{passive:true});
 function resize(){const w=canvas.clientWidth||innerWidth,h=canvas.clientHeight||innerHeight;
  renderer.setSize(w,h,false);camera.aspect=w/h;camera.updateProjectionMatrix();
  knot.position.x=innerWidth<640?0:2.6;core.position.x=knot.position.x}
 resize();addEventListener("resize",resize);
 (function animate(t){requestAnimationFrame(animate);if(scrollY>innerHeight*1.15)return;
  mx+=(tx2-mx)*.045;my+=(ty2-my)*.045;
  knot.rotation.x=t*.00022+my*.6;knot.rotation.y=t*.0003+mx*.8;
  core.rotation.x=-t*.0004;core.rotation.y=t*.00055;
  const s=1+Math.sin(t*.0016)*.07;core.scale.set(s,s,s);
  stars.rotation.y=t*.00003+mx*.12;stars.rotation.x=my*.08;
  camera.position.x=mx*.7;camera.position.y=-my*.5;camera.lookAt(0,0,0);
  renderer.render(scene,camera)})(0);
})();
