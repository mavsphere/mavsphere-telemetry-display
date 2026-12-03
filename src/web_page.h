#pragma once
#include <Arduino.h>

// The single page served by the relay unit at http://192.168.4.1/
// It polls /api/state a few times a second and draws everything in the
// browser, so the ESP32 only has to send small JSON.
static const char WEB_PAGE[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Telemetry</title>
<style>
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;background:#0b0e14;color:#e6e6e6;font:15px system-ui,sans-serif}
header{display:flex;gap:10px;align-items:center;flex-wrap:wrap;padding:10px 14px;background:#141a24;border-bottom:1px solid #243}
h1{font-size:17px;margin:0;flex:1}
.pill{padding:3px 10px;border-radius:12px;background:#333;font-size:13px}
.ok{background:#1b6b35}.bad{background:#8b1e1e}.warn{background:#8a6100}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:12px;padding:12px;max-width:1100px;margin:auto}
.card{background:#141a24;border:1px solid #243;border-radius:10px;padding:10px;text-align:center}
.card h2{font-size:13px;margin:0 0 4px;color:#9aa;font-weight:600;letter-spacing:.06em}
canvas{max-width:100%}
.max{color:#ffb000;font-size:13px}
table{width:100%;border-collapse:collapse;text-align:left}
td{padding:4px 2px;border-bottom:1px solid #1d2635}td:last-child{text-align:right;font-variant-numeric:tabular-nums}
label{display:flex;justify-content:space-between;align-items:center;gap:8px;margin:7px 0;text-align:left}
select,input{background:#0b0e14;color:#e6e6e6;border:1px solid #345;border-radius:6px;padding:5px;width:120px}
button{background:#2a62c9;color:#fff;border:0;border-radius:6px;padding:8px 14px;margin:6px 4px 0;font-size:14px}
button.sec{background:#33404f}
.red{color:#ff5050}
</style></head><body>
<header><h1>Telemetry</h1><span id="mode" class="pill">--</span><span id="arm" class="pill">--</span><span id="link" class="pill bad">NO LINK</span></header>
<main>
<div class="card"><h2>ATTITUDE</h2><canvas id="hz" width="240" height="240"></canvas></div>
<div class="card"><h2>AIRSPEED</h2><canvas id="d0" width="240" height="240"></canvas><div id="m0" class="max"></div></div>
<div class="card"><h2>GROUND SPEED</h2><canvas id="d1" width="240" height="240"></canvas><div id="m1" class="max"></div></div>
<div class="card"><h2>ALTITUDE</h2><canvas id="d2" width="240" height="240"></canvas><div id="m2" class="max"></div></div>
<div class="card"><h2>STATUS</h2><table id="st"></table></div>
<div class="card"><h2>SETTINGS</h2>
<label>Speed units<select id="su"><option value="0">m/s</option><option value="1">mph</option><option value="2">km/h</option><option value="3">knots</option></select></label>
<label>Altitude units<select id="au"><option value="0">metres</option><option value="1">feet</option></select></label>
<label>Overspeed alert<input id="os" type="number" min="0" step="1"></label>
<label>Altitude alert<input id="aa" type="number" min="0" step="10"></label>
<label>Low battery %<select id="ba"><option value="0">Off</option><option>10</option><option>20</option><option>30</option><option>40</option><option>50</option></select></label>
<label>LED strip<select id="led"><option value="0">Off</option><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option></select></label>
<label>Screen brightness<select id="scr"><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option></select></label>
<label>Radio baud rate<select id="bd"><option value="0">9600</option><option value="1">19200</option><option value="2">38400</option><option value="3">57600</option><option value="4">115200</option></select></label>
<label>Wi-Fi name<input id="ap" maxlength="32"></label>
<small>Wi-Fi network is open (no password). Changing its name drops everyone off it; rejoin by the new name. Baud must match the radio's serial port or GPS module.<br></small>
<small>Alert values use the units chosen above; 0 = off.</small><br>
<button id="apply">Apply</button><button id="rst" class="sec">Reset max</button><span id="msg"></span>
</div>
</main>
<script>
const SS=[1,2.2369363,3.6,1.9438445],SN=['m/s','mph','km/h','kt'],SM=[40,80,140,70],ST=[[1,10],[2,10],[5,4],[2,5]];
const AS=[1,3.2808399],AN=['m','ft'],AM=[300,1000],AT=[[10,5],[50,4]];
let S=null,formInit=false;
const $=id=>document.getElementById(id);
function dial(id,val,min,max,tick,major,unit,alert){
 const c=$(id),g=c.getContext('2d'),w=c.width,cx=w/2,cy=w/2,r=w/2-10;
 g.clearRect(0,0,w,w);const a0=.75*Math.PI,sw=1.5*Math.PI;
 const n=Math.round((max-min)/tick);
 g.strokeStyle='#888';g.fillStyle='#ddd';g.font='13px system-ui';g.textAlign='center';g.textBaseline='middle';
 for(let i=0;i<=n;i++){const a=a0+sw*i/n,big=i%major===0,r1=r-(big?14:7);
  g.lineWidth=big?3:1.5;g.strokeStyle=big?'#fff':'#888';
  g.beginPath();g.moveTo(cx+Math.cos(a)*r,cy+Math.sin(a)*r);g.lineTo(cx+Math.cos(a)*r1,cy+Math.sin(a)*r1);g.stroke();
  if(big)g.fillText(Math.round(min+(max-min)*i/n),cx+Math.cos(a)*(r-26),cy+Math.sin(a)*(r-26));}
 return {g,cx,cy,r,a0,sw,min,max,unit,alert};
}
function needle(d,val,mx){
 const {g,cx,cy,r,a0,sw,min,max}=d;
 if(mx!=null&&!isNaN(mx)){const f=Math.max(0,Math.min(1,(mx-min)/(max-min)));
  g.strokeStyle='#ffb000';g.lineWidth=6;g.beginPath();g.arc(cx,cy,r-3,a0+sw*f,a0+sw*Math.min(1,f+.025));g.stroke();}
 if(val!=null){const f=Math.max(0,Math.min(1,(val-min)/(max-min))),a=a0+sw*f;
  g.strokeStyle='#e53935';g.lineWidth=4;g.beginPath();g.moveTo(cx,cy);g.lineTo(cx+Math.cos(a)*(r-18),cy+Math.sin(a)*(r-18));g.stroke();}
 g.fillStyle=d.alert?'#ff5050':'#fff';g.font='bold 30px system-ui';g.textAlign='center';
 g.fillText(val==null?'--':Math.round(val),cx,cy+48);
 g.fillStyle='#9aa';g.font='14px system-ui';g.fillText(d.unit,cx,cy+72);
}
function horizon(roll,pitch,ok){
 const c=$('hz'),g=c.getContext('2d'),w=c.width,h=c.height;g.clearRect(0,0,w,h);
 g.save();g.beginPath();g.arc(w/2,h/2,w/2-2,0,2*Math.PI);g.clip();
 g.translate(w/2,h/2);g.rotate(-(ok?roll:0)*Math.PI/180);g.translate(0,(ok?pitch:0)*h/60);
 g.fillStyle='#4a90e2';g.fillRect(-w,-2*h,2*w,2*h);g.fillStyle='#8b5a2b';g.fillRect(-w,0,2*w,2*h);
 g.fillStyle='#fff';g.fillRect(-w,-1.5,2*w,3);g.restore();
 g.strokeStyle='#ffd500';g.lineWidth=3;g.beginPath();g.moveTo(w/2-30,h/2);g.lineTo(w/2+30,h/2);g.moveTo(w/2,h/2-8);g.lineTo(w/2,h/2+8);g.stroke();
 g.strokeStyle='#000';g.lineWidth=3;g.beginPath();g.arc(w/2,h/2,w/2-2,0,2*Math.PI);g.stroke();
 if(!ok){g.fillStyle='#ff5050';g.font='bold 20px system-ui';g.textAlign='center';g.fillText(S&&S.link?'NO ATTITUDE':'NO LINK',w/2,40);}
}
function f(v,u,sc,dp){return v==null?'--':(v*sc).toFixed(dp||0)+' '+u}
function row(a,b){return '<tr><td>'+a+'</td><td>'+b+'</td></tr>'}
const FIX=['NO GPS','NO FIX','2D','3D','DGPS','RTK FLT','RTK FIX'];
function render(){
 const s=S,ss=SS[s.su]||1,sn=SN[s.su]||'m/s',as=AS[s.au]||1,an=AN[s.au]||'m';
 $('link').textContent=s.link?'LINK OK':'NO LINK';$('link').className='pill '+(s.link?'ok':'bad');
 $('mode').textContent=s.link?(s.nmea?'GPS ONLY':'MODE '+s.mode):'MODE --';
 $('arm').textContent=s.nmea?'':(s.armed?'ARMED':'DISARMED');$('arm').className='pill '+(s.armed?'ok':'warn');
 horizon(s.roll,s.pitch,s.att);
 const ds=[['d0',s.asp,'masp',s.vfr,s.aOver,'m0'],['d1',s.gs,'mgs',s.gsok,false,'m1']];
 for(const [id,v,mk,ok,al,mid] of ds){
  const t=ST[s.su]||ST[0],d=dial(id,0,0,SM[s.su],t[0],t[1],sn,al);
  needle(d,ok&&s.link?v*ss:null,s[mk]==null?null:s[mk]*ss);
  $(mid).textContent=s[mk]==null?'MAX --':'MAX '+Math.round(s[mk]*ss)+' '+sn;}
 {const t=AT[s.au]||AT[0],d=dial('d2',0,0,AM[s.au],t[0],t[1],an,s.aAlt);
  needle(d,s.pos&&s.link?s.alt*as:null,s.malt==null?null:s.malt*as);
  $('m2').textContent=s.malt==null?'MAX --':'MAX '+Math.round(s.malt*as)+' '+an;}
 const cl=s.au?[196.850394,'ft/min']:[1,'m/s'],t=s.flt;
 let hd='--';if(s.home!=null){const v=s.home*as;hd=(s.au?(v>=5280?(v/5280).toFixed(2)+' mi':v.toFixed(0)+' ft'):(v>=1000?(v/1000).toFixed(1)+' km':v.toFixed(0)+' m'))+' @ '+String(Math.round(s.hbrg)).padStart(3,'0')+'°';}
 $('st').innerHTML=
  row('Battery',s.sys&&s.batV!=null?s.batV.toFixed(1)+' V'+(s.batPct>=0?' &nbsp;'+s.batPct+'%':'')+(s.batA!=null?' &nbsp;'+s.batA.toFixed(1)+' A':''):'--')+
  row('GPS',s.gps?(FIX[s.fix]||'?')+(s.sats>=0?', '+s.sats+' sat':'')+(s.hdop!=null?', HDOP '+s.hdop.toFixed(1):''):'--')+
  row('Radio',s.radio?'local '+s.rssi+'% / remote '+s.rrssi+'%':'--')+
  row('Climb',(s.vfr||s.nmea)&&s.link?(s.climb*cl[0]).toFixed(1)+' '+cl[1]:'--')+
  row('Home',hd)+row('Flight time',s.nmea?'--':String(Math.floor(t/60)).padStart(2,'0')+':'+String(t%60).padStart(2,'0'))+
  row('Overspeed','<span class="'+(s.aOver?'red':'')+'">'+(s.aOver?'ALERT':'ok')+'</span>');
 if(!formInit){formInit=true;fill();}
}
function fill(){const s=S;
 $('su').value=s.su;$('au').value=s.au;
 $('os').value=s.os>0?Math.round(s.os*SS[s.su]):0;$('aa').value=s.aa>0?Math.round(s.aa*AS[s.au]):0;
 $('ba').value=s.ba;$('led').value=s.led;$('scr').value=s.scr;$('bd').value=s.bd;$('ap').value=s.ap;}
async function post(url,body){const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});return r.ok}
$('apply').onclick=async()=>{
 const su=+$('su').value,au=+$('au').value;
 const b=new URLSearchParams({su,au,os:(+$('os').value/SS[su]).toFixed(3),aa:(+$('aa').value/AS[au]).toFixed(2),ba:$('ba').value,led:$('led').value,scr:$('scr').value,bd:$('bd').value,ap:$('ap').value});
 $('msg').textContent=(await post('/api/set',b.toString()))?'Saved':'Failed';setTimeout(()=>$('msg').textContent='',2000);};
$('rst').onclick=async()=>{await post('/api/resetmax','');};
$('su').onchange=$('au').onchange=()=>{ // keep the alert numbers meaning the same speed or height
 const s=S,su=+$('su').value,au=+$('au').value;
 $('os').value=s.os>0?Math.round(s.os*SS[su]):0;$('aa').value=s.aa>0?Math.round(s.aa*AS[au]):0;};
async function tick(){
 try{const r=await fetch('/api/state',{cache:'no-store'});S=await r.json();render();}
 catch(e){$('link').textContent='NO WIFI';$('link').className='pill bad';}
 setTimeout(tick,250);}
tick();
</script></body></html>)rawliteral";
