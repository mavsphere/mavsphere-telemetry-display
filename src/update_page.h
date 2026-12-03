#pragma once
#include <Arduino.h>

static const char UPDATE_PAGE[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Firmware update</title>
<style>body{font:16px system-ui,sans-serif;background:#0b0f16;color:#eee;max-width:32em;margin:1.5em auto;padding:0 1em}
input,button{font:inherit;margin:.5em 0}button{padding:.5em 1.5em}progress{width:100%}label{display:block}</style></head><body>
<h2>Firmware update</h2>
<p>Choose this unit's update file: <b>firmware.bin</b> from your own build, or <b>...-update.bin</b> from a release.</p>
<input type="file" id="f" accept=".bin">
<label><input type="checkbox" id="force"> Change build (another role for the same board)</label>
<button id="go">Upload and install</button>
<progress id="p" max="100" value="0" hidden></progress>
<p id="msg"></p>
<p>Do not switch the unit off while it is installing. Settings are kept.</p>
<script>
const $=i=>document.getElementById(i);
$('go').onclick=()=>{const f=$('f').files[0];if(!f){$('msg').textContent='Choose a file first.';return}
 const d=new FormData();d.append('firmware',f);const x=new XMLHttpRequest();
 x.open('POST','/update'+($('force').checked?'?force=1':''));
 x.upload.onprogress=e=>{if(e.lengthComputable)$('p').value=100*e.loaded/e.total};
 x.onload=()=>{$('go').disabled=x.status==200;$('msg').textContent=x.responseText};
 x.onerror=()=>{$('go').disabled=false;$('msg').textContent='Upload failed: connection lost.'};
 $('p').hidden=false;$('go').disabled=true;$('msg').textContent='Uploading...';x.send(d);};
</script></body></html>)rawliteral";
