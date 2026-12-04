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
<header><h1>Telemetry</h1><span id="alert" class="pill bad" hidden></span><span id="mode" class="pill">--</span><span id="arm" class="pill">--</span><span id="link" class="pill bad">NO LINK</span></header>
<main>
<div class="card"><h2>ATTITUDE</h2><canvas id="hz" width="240" height="240"></canvas></div>
<div class="card"><h2>AIRSPEED</h2><canvas id="d0" width="240" height="240"></canvas><div id="m0" class="max"></div></div>
<div class="card"><h2>GROUND SPEED</h2><canvas id="d1" width="240" height="240"></canvas><div id="m1" class="max"></div></div>
<div class="card"><h2>ALTITUDE</h2><canvas id="d2" width="240" height="240"></canvas><div id="m2" class="max"></div></div>
<div class="card"><h2>VARIO</h2><canvas id="va" width="240" height="240"></canvas></div>
<div class="card"><h2>FIND AIRCRAFT</h2><table id="fd"></table></div>
<div class="card"><h2>STATUS</h2><table id="st"></table></div>
<div class="card"><h2>BATTERY</h2><table id="bt"></table></div>
<div class="card"><h2>FLIGHT SUMMARY</h2><table id="fs"></table></div>
<div class="card"><h2>SETTINGS</h2>
<label>Speed units<select id="su"><option value="0">m/s</option><option value="1">mph</option><option value="2">km/h</option><option value="3">knots</option></select></label>
<label>Altitude units<select id="au"><option value="0">metres</option><option value="1">feet</option></select></label>
<label>Overspeed alert<input id="os" type="number" min="0" step="1"></label>
<label>Altitude alert<input id="aa" type="number" min="0" step="10"></label>
<label>Low battery %<select id="ba"><option value="0">Off</option><option>10</option><option>20</option><option>30</option><option>40</option><option>50</option></select></label>
<label>LED strip<select id="led"><option value="0">Off</option><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option></select></label>
<label>Screen brightness<select id="scr"><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option></select></label>
<label>Min height alert<input id="mn" type="number" min="0" step="1"></label>
<label>Low voltage (V)<input id="bv" type="number" min="0" step="0.1"></label>
<label>Used mAh alert<input id="mh" type="number" min="0" step="50"></label>
<label>Weak signal %<select id="lq"><option value="0">Off</option><option>20</option><option>30</option><option>40</option><option>50</option><option>60</option><option>70</option><option>80</option></select></label>
<label>GPS lost alert<select id="ga"><option value="0">Off</option><option value="1">On</option></select></label>
<label>Speed dial max<input id="sr" type="number" min="-1" step="10"></label>
<label>Altitude dial max<input id="ar" type="number" min="-1" step="50"></label>
<label>Buzzer / vibration<select id="bz"><option value="0">Off</option><option value="1">On</option></select></label>
<label>Vario tones<select id="vb"><option value="0">Off</option><option value="1">On</option></select></label>
<label>Extra pages<select id="xp"><option value="0">Off</option><option value="1">On</option></select></label>
<label>Auto find page<select id="af"><option value="0">Off</option><option value="1">On</option></select></label>
<label>Protocol<select id="pr"><option value="0">Auto</option><option value="1">MAVLink</option><option value="2">NMEA GPS</option><option value="3">CRSF/ELRS</option><option value="4">LTM</option><option value="5">FrSky S.Port</option></select></label>
<label>Radio baud rate<select id="bd"><option value="5">2400</option><option value="0">9600</option><option value="1">19200</option><option value="2">38400</option><option value="3">57600</option><option value="4">115200</option><option value="6">420000</option></select></label>
<label>Ask flight controller for streams<select id="rq"><option value="0">Off</option><option value="1">On (transmits)</option></select></label>
<label>Flight log<select id="fl"><option value="0">Off</option><option value="1">Flights</option><option value="2">Always</option></select></label>
<small><a href="/log.csv" download="flight-log.csv" style="color:inherit">Download flight log (CSV)</a></small><br>
<label>Wi-Fi name<input id="ap" maxlength="32"></label>
<label>New Wi-Fi password<input id="pw" type="password" maxlength="63" autocomplete="new-password" placeholder="unchanged"></label>
<label>Remove password<select id="pwoff"><option value="0">No</option><option value="1">Yes</option></select></label>
<small id="pwstate"></small><br>
<small>Changing the Wi-Fi name or password drops everyone off; rejoin with the new one. Passwords need 8 characters or more. Baud must match the radio's serial port or GPS module.<br></small>
<small>Alert values use the units chosen above; 0 = off. Dial max: 0 = standard, -1 = auto.</small><br>
<small id="locked" class="red" hidden>Settings are locked on the unit: its menu, Web settings lock.<br></small>
<button id="apply">Apply</button><button id="rst" class="sec">Reset max</button><span id="msg"></span>
</div>
</main>
<script>
const SS=[1,2.2369363,3.6,1.9438445],SN=['m/s','mph','km/h','kt'];
const AS=[1,3.2808399],AN=['m','ft'];
const SRC=['','MAVLink','NMEA GPS','CRSF/ELRS','LTM','FrSky S.Port'];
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
function vario(v,unit,sc,dp){
 const c=$('va'),g=c.getContext('2d'),w=c.width,h=c.height,top=20,len=200,mid=top+len/2;g.clearRect(0,0,w,h);
 g.fillStyle='#282c34';g.fillRect(50,top,34,len);
 if(v!=null){const k=Math.max(-1,Math.min(1,v/5))*len/2;g.fillStyle=v>=0?'#43a047':'#fb8c00';g.fillRect(50,k>=0?mid-k:mid,34,Math.abs(k));}
 g.fillStyle='#fff';for(let i=-4;i<=4;i++)g.fillRect(i?86:44,mid-i*len/10,i?8:52,i?1:3);
 g.textAlign='left';g.font='bold 36px system-ui';g.fillText(v==null?'--':(v>0?'+':'')+(v*sc).toFixed(dp),108,mid);
 g.fillStyle='#9aa';g.font='14px system-ui';g.fillText(unit,110,mid+26);
}
function dist(v,au){if(v==null)return '--';const x=v*(AS[au]||1);return au?(x>=5280?(x/5280).toFixed(2)+' mi':x.toFixed(0)+' ft'):(x>=1000?(x/1000).toFixed(1)+' km':x.toFixed(0)+' m');}
function hms(t){return String(Math.floor(t/60)).padStart(2,'0')+':'+String(t%60).padStart(2,'0')}
function render(){
 const s=S,ss=SS[s.su]||1,sn=SN[s.su]||'m/s',as=AS[s.au]||1,an=AN[s.au]||'m';
 $('link').textContent=s.link?'LINK OK':'NO LINK';$('link').className='pill '+(s.link?'ok':'bad');
 $('alert').hidden=!s.alert;$('alert').textContent=s.alert;
 $('mode').textContent=s.link?(s.nmea?'GPS ONLY':(s.mode?'MODE '+s.mode:SRC[s.src]||'')):'MODE --';
 $('arm').textContent=s.armk?(s.armed?'ARMED':'DISARMED'):'';$('arm').hidden=!s.armk;$('arm').className='pill '+(s.armed?'ok':'warn');
 horizon(s.roll,s.pitch,s.att);
 const ds=[['d0',s.asp,'masp',s.vfr,s.aOver,'m0',s.r0],['d1',s.gs,'mgs',s.gsok,false,'m1',s.r1]];
 for(const [id,v,mk,ok,al,mid,r] of ds){
  const d=dial(id,0,0,r[0],r[1],r[2],sn,al);
  needle(d,ok&&s.link?v*ss:null,s[mk]==null?null:s[mk]*ss);
  $(mid).textContent=s[mk]==null?'MAX --':'MAX '+Math.round(s[mk]*ss)+' '+sn;}
 {const d=dial('d2',0,0,s.r2[0],s.r2[1],s.r2[2],an,s.aAlt||s.aMin);
  needle(d,s.pos&&s.link?s.alt*as:null,s.malt==null?null:s.malt*as);
  $('m2').textContent=s.malt==null?'MAX --':'MAX '+Math.round(s.malt*as)+' '+an;}
 const cl=s.au?[196.850394,'ft/min',0]:[1,'m/s',1];
 vario(s.clok?s.climb:null,cl[1],cl[0],cl[2]);
 let hd=dist(s.home,s.au);if(s.home!=null)hd+=' @ '+String(Math.round(s.hbrg)).padStart(3,'0')+'°';
 const red=(t,on)=>on?'<span class="red">'+t+'</span>':t;
 $('st').innerHTML=
  row('GPS',red(s.aGps?'LOST':(s.gps?(FIX[s.fix]||'?')+(s.sats>=0?', '+s.sats+' sat':'')+(s.hdop!=null?', HDOP '+s.hdop.toFixed(1):''):'--'),s.aGps))+
  row('Radio',red(s.radio&&s.rssi>=0?(s.rrssi>=0?'local '+s.rssi+'% / remote '+s.rrssi+'%':s.rssi+'%'):'--',s.aSig))+
  row('Climb',s.clok?(s.climb*cl[0]).toFixed(1)+' '+cl[1]:'--')+
  row('Home',hd)+row(s.armk?'Flight time':'Moving time',hms(s.flt))+
  row('Source',s.link?SRC[s.src]||'--':'--')+
  row('Alert',red(s.alert||'none',!!s.alert));
 const on=s.sys&&s.link;
 $('bt').innerHTML=
  row('Voltage',red(on&&s.batV!=null?s.batV.toFixed(1)+' V':'--',s.aBatt))+
  row('Charge',on&&s.batPct>=0?s.batPct+'%':'--')+
  row('Current',on&&s.batA!=null?s.batA.toFixed(1)+' A':'--')+
  row('Used',s.mah!=null?s.mah+' mAh':'--')+
  row('Lowest',s.minV!=null?s.minV.toFixed(1)+' V':'--')+
  (on&&s.cells>1?row('Weakest of '+s.cells+' cells',s.cellV.toFixed(2)+' V'):'')+
  (on&&s.temp!=null?row('Temperature',s.temp+' °C'):'');
 const sp=v=>v==null?'--':Math.round(v*ss)+' '+sn;
 $('fs').innerHTML=row(s.armk?'Flight time':'Moving time',hms(s.flt))+row('Max airspeed',sp(s.masp))+row('Max ground speed',sp(s.mgs))+
  row('Max altitude',s.malt==null?'--':Math.round(s.malt*as)+' '+an)+row('Distance travelled',dist(s.trip,s.au))+row('Farthest from home',dist(s.far,s.au))+
  row('Best climb',s.mup==null?'--':(s.mup*cl[0]).toFixed(cl[2])+' '+cl[1])+row('Fastest sink',s.mdn==null?'--':(s.mdn*cl[0]).toFixed(cl[2])+' '+cl[1]);
 $('locked').hidden=!s.lk;$('apply').disabled=$('rst').disabled=!!s.lk;
 $('pwstate').textContent=s.hp?'A password is set.':'The network is open (no password).';
 find();
 if(!formInit){formInit=true;fill();}
}
// Where the aircraft is, or was last seen. Redrawn only when it changes, so the link stays tappable.
let findHtml='';
function find(){const s=S,live=s.lat!=null,la=live?s.lat:s.llat,lo=live?s.lon:s.llon;let h;
 if(la==null)h=row('Position','none yet');
 else{const at=la.toFixed(5)+', '+lo.toFixed(5),brg=v=>' @ '+String(Math.round(v)).padStart(3,'0')+'°';
  h=row('Showing',live?'position now':s.lost?'<span class="red">LAST SEEN</span>':s.lsav?'saved earlier':'last flight')+row('Position',at);
  if(live)h+=row('To home',s.home==null?'--':dist(s.home,s.au)+brg(s.hbrg));
  else h+=row('From home',s.ldist==null?'--':dist(s.ldist,s.au)+brg(s.lbrg))+row('Height',Math.round(s.lalt*(AS[s.au]||1))+' '+(AN[s.au]||'m'))+(s.lage>=0?row('Seen',hms(s.lage)+' ago'):'');
  h+=row('Map','<a style="color:#6cf" target="_blank" rel="noopener" href="https://maps.google.com/?q='+la.toFixed(6)+','+lo.toFixed(6)+'">open</a>');}
 if(h!==findHtml){findHtml=h;$('fd').innerHTML=h;}}
// Settings held in SI units on the unit, shown in the chosen units.
function shown(v,k){return v>0?Math.round(v*k):v<0?-1:0}
function fillUnits(){const s=S,su=+$('su').value,au=+$('au').value;
 $('os').value=shown(s.os,SS[su]);$('aa').value=shown(s.aa,AS[au]);$('mn').value=shown(s.mn,AS[au]);
 $('sr').value=shown(s.sr,SS[su]);$('ar').value=shown(s.ar,AS[au]);}
function fill(){const s=S;
 for(const k of ['su','au','ba','led','scr','bd','ap','pr','lq','ga','bz','vb','xp','af','mh','rq','fl'])$(k).value=s[k];
 $('bv').value=s.bv>0?s.bv.toFixed(1):0;fillUnits();}
async function post(url,body){const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});return r.ok}
$('apply').onclick=async()=>{
 const su=+$('su').value,au=+$('au').value,si=(id,k)=>{const v=+$(id).value;return v>0?(v/k).toFixed(3):v<0?-1:0};
 const p={su,au,os:si('os',SS[su]),aa:si('aa',AS[au]),mn:si('mn',AS[au]),sr:si('sr',SS[su]),ar:si('ar',AS[au])};
 for(const k of ['ba','led','scr','bd','ap','pr','lq','ga','bz','vb','xp','af','bv','mh','pw','pwoff','rq','fl'])p[k]=$(k).value;
 if(p.pw&&p.pw.length<8){$('msg').textContent='Password too short';return}
 const ok=await post('/api/set',new URLSearchParams(p).toString());if(ok){$('pw').value='';$('pwoff').value=0}
 $('msg').textContent=ok?'Saved':'Failed';setTimeout(()=>$('msg').textContent='',2000);};
$('rst').onclick=async()=>{await post('/api/resetmax','');};
$('su').onchange=$('au').onchange=fillUnits; // keep the numbers meaning the same speed or height
async function tick(){
 try{const r=await fetch('/api/state',{cache:'no-store'});S=await r.json();render();}
 catch(e){$('link').textContent='NO WIFI';$('link').className='pill bad';}
 setTimeout(tick,250);}
tick();
</script></body></html>)rawliteral";
