"use strict";
const $=(s,c=document)=>c.querySelector(s),$$=(s,c=document)=>[...c.querySelectorAll(s)];
$("#year").textContent=new Date().getFullYear();
setTimeout(()=>$("#loader").classList.add("done"),1250);
addEventListener("scroll",()=>{const h=document.documentElement;
 $(".progress").style.width=(h.scrollTop/(h.scrollHeight-h.clientHeight)*100)+"%"},{passive:true});
// Reveal fallback + GSAP
if(window.gsap&&window.ScrollTrigger){gsap.registerPlugin(ScrollTrigger);
 $$(".reveal").forEach(el=>gsap.to(el,{opacity:1,y:0,duration:1,ease:"power3.out",
  scrollTrigger:{trigger:el,start:"top 88%"}}));
 gsap.from(".hero-copy > *",{y:46,opacity:0,duration:1,stagger:.1,ease:"power3.out",delay:1.15});
 gsap.from(".hero-photo",{y:70,opacity:0,rotate:6,duration:1.2,ease:"power3.out",delay:1.35});
 $$("h2").forEach(h=>gsap.from(h,{x:-60,opacity:0,duration:1,ease:"power3.out",scrollTrigger:{trigger:h,start:"top 86%"}}));
}else $$(".reveal").forEach(el=>{el.style.opacity=1;el.style.transform="none"});
// Photo tilt
$$(".hero-photo,.about-photo,.skill").forEach(el=>{
 el.addEventListener("pointermove",e=>{const r=el.getBoundingClientRect();
  const x=(e.clientX-r.left)/r.width-.5,y=(e.clientY-r.top)/r.height-.5;
  el.style.transform=`perspective(1000px) rotateY(${x*9}deg) rotateX(${-y*9}deg)`});
 el.addEventListener("pointerleave",()=>el.style.transform="");
});
// Three.js red particle wave
(function(){const canvas=$("#webgl");if(!canvas||!window.THREE)return;
 const renderer=new THREE.WebGLRenderer({canvas,alpha:true,antialias:true});
 renderer.setPixelRatio(Math.min(devicePixelRatio,innerWidth<640?1:1.6));
 const scene=new THREE.Scene(),camera=new THREE.PerspectiveCamera(58,1,.1,100);camera.position.set(0,2.4,11);
 const geo=new THREE.PlaneGeometry(26,15,90,52),pos=geo.attributes.position,base=pos.array.slice();
 const pts=new THREE.Points(geo,new THREE.PointsMaterial({color:0xff2a1e,size:.055,transparent:true,opacity:.75}));
 pts.rotation.x=-.55;pts.position.y=-2.6;scene.add(pts);
 const ring=new THREE.Mesh(new THREE.TorusGeometry(3.4,.025,12,160),
  new THREE.MeshBasicMaterial({color:0xff1e1e,transparent:true,opacity:.65}));
 ring.position.set(4.6,2.2,-3);scene.add(ring);
 let mx=0,my=0,tx=0,ty=0;
 addEventListener("pointermove",e=>{tx=(e.clientX/innerWidth-.5)*2;ty=(e.clientY/innerHeight-.5)*2},{passive:true});
 function resize(){renderer.setSize(innerWidth,innerHeight,false);camera.aspect=innerWidth/innerHeight;camera.updateProjectionMatrix()}
 resize();addEventListener("resize",resize);
 (function anim(t){requestAnimationFrame(anim);mx+=(tx-mx)*.04;my+=(ty-my)*.04;
  for(let i=0;i<pos.count;i++){const x=base[i*3],y=base[i*3+1];
   pos.array[i*3+2]=Math.sin(x*.55+t*.0011)*.55+Math.cos(y*.7+t*.0009)*.45+Math.sin((x-mx*7)**2*.08)*.25}
  pos.needsUpdate=true;ring.rotation.x=t*.00035+my*.5;ring.rotation.y=t*.00045+mx*.7;
  camera.position.x=mx*.8;camera.position.y=2.4-my*.5;camera.lookAt(0,0,0);
  renderer.render(scene,camera)})(0);
})();
if("serviceWorker" in navigator&&location.protocol.startsWith("http"))navigator.serviceWorker.register("service-worker.js").catch(()=>{});
