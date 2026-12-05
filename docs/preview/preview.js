// The small moving figures on the front page: a few public clips of the reference library drawn as stick figures, so
// a visitor sees what the program does before downloading it. The joint positions are docs/preview/clips.json, built
// by tools/site/build_preview.py from the BVH files in library/ (Mesh2Motion, CC0 1.0). Nothing is fetched from
// another site and nothing is stored.
// The figures stop when the visitor presses Pause, when they are scrolled out of sight, and they start stopped when the
// system asks for less motion (prefers-reduced-motion). Without JavaScript the section shows its text only.
// Licensed under the GNU General Public License version 2 or later.
(function(){
'use strict';
var root=document.getElementById('moves');
if(!root||!window.fetch||!window.requestAnimationFrame)return;
var box=root.querySelector('.moves'),btn=root.querySelector('#moves-toggle');
if(!box||!btn)return;
var canvases=[].slice.call(box.querySelectorAll('canvas[data-clip]'));
var reduced=!!(window.matchMedia&&window.matchMedia('(prefers-reduced-motion: reduce)').matches);
var clips={},scale=0,playing=!reduced,visible=true,raf=0,t0=0,tPaused=0;

function colours(c){var s=getComputedStyle(c);return {fg:s.getPropertyValue('--text').trim()||'#1C1E22',
  muted:s.getPropertyValue('--text-muted').trim()||'#535963',accent:s.getPropertyValue('--accent').trim()||'#1F63C9',
  bg:s.getPropertyValue('--surface-raised').trim()||'#E9EBEF'};}
function fit(canvas){var r=window.devicePixelRatio||1,w=canvas.clientWidth||160,h=canvas.clientHeight||200;
  if(canvas.width!==Math.round(w*r)||canvas.height!==Math.round(h*r)){canvas.width=Math.round(w*r);canvas.height=Math.round(h*r);}
  var g=canvas.getContext('2d');g.setTransform(r,0,0,r,0,0);return {g:g,w:w,h:h};}

// one size for every figure, so a jump looks like a jump and not like a bigger figure
function measure(list){
  var top=1,side=1;
  list.forEach(function(c){c.frames.forEach(function(f){for(var k=0;k<f.length;k+=3){
    if(f[k+1]>top)top=f[k+1];var d=Math.sqrt(f[k]*f[k]+f[k+2]*f[k+2]);if(d>side)side=d;}});});
  return {top:top,side:side};
}

// the figure turns slowly from side to side, so the eye sees it is 3D
function yawAt(t){return -0.45+0.35*Math.sin(t*0.5);}

function draw(canvas,clip,f,yaw){
  var d=fit(canvas),g=d.g,k=colours(canvas),pad=12,cy=Math.cos(yaw),sy=Math.sin(yaw);
  var s=Math.min((d.h-pad*2)/scale.top,(d.w/2-pad)/scale.side),cx=d.w/2,base=d.h-pad;
  g.clearRect(0,0,d.w,d.h);g.fillStyle=k.bg;g.fillRect(0,0,d.w,d.h);
  g.strokeStyle=k.muted;g.lineWidth=1;g.beginPath();g.moveTo(pad,base+.5);g.lineTo(d.w-pad,base+.5);g.stroke();
  var p=clip.frames[f],par=clip.parents;
  function X(j){return cx+(p[j*3]*cy+p[j*3+2]*sy)*s;}
  function Y(j){return base-p[j*3+1]*s;}
  g.strokeStyle=k.accent;g.lineWidth=3;g.lineCap='round';g.lineJoin='round';g.beginPath();
  for(var j=0;j<par.length;j++){if(par[j]<0)continue;g.moveTo(X(par[j]),Y(par[j]));g.lineTo(X(j),Y(j));}
  g.stroke();
  // the head as a small round, the hip as a dot, so the figure reads as a person
  var head=clip.head;
  if(head>=0){var r=Math.max(3,scale.top*0.05*s);g.fillStyle=k.bg;g.beginPath();g.arc(X(head),Y(head)-r*0.6,r,0,Math.PI*2);g.fill();g.stroke();}
  g.fillStyle=k.fg;g.beginPath();g.arc(X(0),Y(0),3,0,Math.PI*2);g.fill();
}

function frameAt(clip,t){return Math.floor(Math.max(0,t)*clip.fps)%clip.frames.length;}
function drawAll(t){
  var yaw=reduced?-0.45:yawAt(t);
  canvases.forEach(function(c){var clip=clips[c.getAttribute('data-clip')];if(!clip)return;
    var f=frameAt(clip,t);draw(c,clip,f,yaw);c.setAttribute('data-frame',String(f));});
}
function tick(now){
  raf=0;if(!playing||!visible)return;
  drawAll((now-t0)/1000);raf=requestAnimationFrame(tick);
}
function run(){
  if(raf||!playing||!visible)return;
  var now=performance.now();t0=now-tPaused*1000;raf=requestAnimationFrame(tick);
}
function halt(){
  if(!raf)return;
  cancelAnimationFrame(raf);raf=0;tPaused=(performance.now()-t0)/1000;
}
function label(){
  btn.textContent=btn.getAttribute(playing?'data-pause':'data-play');
  root.setAttribute('data-playing',playing?'true':'false');
}

btn.addEventListener('click',function(){
  if(playing){halt();playing=false;}else{playing=true;run();}
  label();
});

fetch(box.getAttribute('data-clips')).then(function(r){if(!r.ok)throw new Error(String(r.status));return r.json();})
.then(function(data){
  data.clips.forEach(function(c){if(typeof c.head!=='number')c.head=-1;clips[c.id]=c;});
  scale=measure(data.clips);
  root.setAttribute('data-ready','true');
  btn.hidden=false;
  // a still frame from the middle of the move when the figures start stopped
  if(!playing)tPaused=1.2;
  drawAll(tPaused);label();run();
  if('IntersectionObserver' in window){
    new IntersectionObserver(function(es){var v=es.some(function(e){return e.isIntersecting;});
      if(v===visible)return;visible=v;if(v)run();else halt();}).observe(box);
  }
  window.addEventListener('resize',function(){if(!raf)drawAll(tPaused);});
  // a theme switch changes the colours: redraw a stopped figure
  new MutationObserver(function(){if(!raf)drawAll(tPaused);}).observe(document.documentElement,{attributes:true,attributeFilter:['data-theme']});
})
.catch(function(){root.setAttribute('data-ready','error');});
})();
