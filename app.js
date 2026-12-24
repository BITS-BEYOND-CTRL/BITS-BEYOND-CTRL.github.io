"use strict";
const savedTheme=localStorage.getItem("ak-portfolio-theme");
if(savedTheme==="dark"||(!savedTheme&&matchMedia("(prefers-color-scheme: dark)").matches)){
  document.documentElement.dataset.theme="dark";
}
document.querySelector("#themeToggle").addEventListener("click",()=>{
  const dark=document.documentElement.dataset.theme!=="dark";
  document.documentElement.dataset.theme=dark?"dark":"light";
  localStorage.setItem("ak-portfolio-theme",dark?"dark":"light");
});
document.querySelector("#copyGithub").addEventListener("click",async()=>{
  const url="https://github.com/BITS-BEYOND-CTRL";
  const status=document.querySelector("#copyStatus");
  try{
    await navigator.clipboard.writeText(url);
    status.textContent="GitHub link copied.";
  }catch{
    status.textContent=url;
  }
});
document.querySelector("#year").textContent=new Date().getFullYear();
if("serviceWorker"in navigator&&location.protocol.startsWith("http")){
  navigator.serviceWorker.register("service-worker.js").catch(()=>{});
}
