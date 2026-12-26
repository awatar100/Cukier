// Strona ustawien (PL i EN jednoczesnie), bez zasobow z internetu.
#pragma once
#include <pgmspace.h>

static const char STRONA[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="icon" href="data:,"><title>Cukier</title>
<style>
body{background:#0d0600;color:#ff8400;font:18px/1.4 'Courier New',monospace;margin:0 auto;padding:12px;max-width:640px}
h1{font-size:28px;margin:8px 0}fieldset{border:1px solid #ff8400;background:#1a0c00;margin:0 0 16px;padding:12px}legend{font-weight:bold;padding:0 6px}
label{display:block;margin:12px 0 4px}input,select{background:#1a0c00;border:1px solid #ff8400;color:#ff8400;padding:8px;font:inherit;width:100%;box-sizing:border-box;min-height:44px}
input[type=range]{padding:0;accent-color:#ff8400}button{font:bold 20px 'Courier New',monospace;background:#331a00;color:#ff8400;border:1px solid #ff8400;padding:12px;margin:6px 0;width:100%;min-height:52px}
button.g{background:#ff8400;color:#0d0600}:focus-visible{outline:3px solid #ffd9ad}.b{background:#ff8400;color:#0d0600;font-weight:bold;padding:10px;margin:8px 0}[hidden]{display:none}footer{font-size:16px;text-align:center}a{color:inherit;display:inline-block;padding:10px 0}
</style></head><body>
<h1>CUKIER</h1>
<p><b>To tylko podgląd. Nie zastępuje alarmów pompy i nie służy do dawkowania insuliny. / View only. It does not replace the pump alarms and must not be used for insulin dosing.</b></p>
<div class="b" id="stan" role="status">…</div>
<div class="b" id="cisza" hidden></div>
<form id="f">
<fieldset><legend>Sieć / Network</legend>
<label for="ssid">Nazwa Wi-Fi / Wi-Fi name</label><input id="ssid" name="ssid" maxlength="32" autocapitalize="off" autocomplete="off">
<label for="haslo">Hasło Wi-Fi / Wi-Fi password</label><input id="haslo" name="haslo" type="password" maxlength="64" autocomplete="new-password">
<small id="hinfo"></small>
<label for="ip">Adres IP proxy (port 1999) / Proxy IP address (port 1999)</label><input id="ip" name="ip" inputmode="decimal" placeholder="192.168.1.10" maxlength="15">
<label for="okres_min">Odpytywanie proxy: <b id="o_okres_min"></b> min / Proxy polling</label><input id="okres_min" name="okres_min" type="range" min="1" max="15">
</fieldset>
<fieldset><legend>Wyświetlacz / Display</legend>
<label for="jasnosc">Jasność / Brightness: <b id="o_jasnosc"></b></label><input id="jasnosc" name="jasnosc" type="range" min="0" max="15">
<label for="wys_cyfr">Wysokość cyfr / Digit height</label><select id="wys_cyfr" name="wys_cyfr"><option>5<option>6<option>7</select>
<label for="jezyk">Język matrycy / Display language</label><select id="jezyk" name="jezyk"><option value="0">PL<option value="1">EN</select>
<label for="modul4">Moduł 4 / Module 4</label><select id="modul4" name="modul4"><option value="1">strzałka / arrow<option value="0">wykres / chart</select>
<label for="skala_wlasna">Skala wykresu / Chart scale</label><select id="skala_wlasna" name="skala_wlasna"><option value="0">pełna / full 50-400<option value="1">własna / custom</select>
<div id="wl"><label for="skala_od">Od / From (50-400 mg/dl)</label><input id="skala_od" name="skala_od" type="number" min="50" max="400">
<label for="skala_do">Do / To (min. 40 więcej / more)</label><input id="skala_do" name="skala_do" type="number" min="50" max="400"></div>
<p>Jeden punkt / One dot ≈ <b id="punkt"></b> mg/dl</p>
</fieldset>
<fieldset><legend>Buzer / Buzzer</legend>
<div class="b" id="nieaktywny" hidden>Buzer nieaktywny / Buzzer inactive</div>
<label for="prog_niski">Próg niski 50-120, puste = brak alarmu / Low limit, empty = no alarm</label><input id="prog_niski" name="prog_niski" type="number" min="50" max="120">
<label for="prog_wysoki">Próg wysoki 160-380, puste = brak alarmu / High limit, empty = no alarm</label><input id="prog_wysoki" name="prog_wysoki" type="number" min="160" max="380">
<label for="powtarzanie">Powtarzanie alarmu / Repeat alarm</label><select id="powtarzanie" name="powtarzanie"><option value="0">wyłączone / off<option value="1">włączone / on</select>
<label for="odstep_s">Odstęp powtórzeń / Repeat every: <b id="o_odstep_s"></b> s</label><input id="odstep_s" name="odstep_s" type="range" min="30" max="120" step="5">
<button type="button" id="test">Test buzera / Buzzer test</button>
<button type="button" id="wycisz">Wycisz 30 min / Mute 30 min</button>
</fieldset>
<div class="b" id="wynik" role="alert" hidden></div>
<button class="g" id="zapisz">Zapisz / Save</button>
</form>
<footer><a href="https://spec-electronic.pl" target="_blank" rel="noopener noreferrer">Made by Pawel Romanowski BSD license</a></footer>
<script>
const $=i=>document.getElementById(i),f=$('f');let d;
const N={ssid:'Nazwa Wi-Fi / Wi-Fi name',haslo:'Hasło Wi-Fi (8-64 znaki) / Wi-Fi password (8-64 characters)',ip:'Adres IP proxy / Proxy IP address',skala_od:'Skala od / Scale from',skala_do:'Skala: różnica min. 40 / Scale: difference min. 40',prog_niski:'Próg niski 50-120 / Low limit',prog_wysoki:'Próg wysoki 160-380 / High limit'};
const S={ok:'Połączono z proxy / Connected to proxy',czekam:'Łączenie z proxy… / Connecting to proxy…',brak_ssid:'Wpisz nazwę i hasło Wi-Fi / Enter Wi-Fi name and password',wifi:'BRAK SIECI: brak połączenia z Wi-Fi / NO NETWORK: Wi-Fi not connected',brak_ip:'Wpisz adres IP proxy / Enter the proxy IP address',proxy:'BRAK SIECI: Wi-Fi działa, proxy nie odpowiada / NO NETWORK: Wi-Fi works, proxy does not answer'};
const Z={NoServer:'Proxy nie ma połączenia z CareLink / Proxy cannot reach CareLink',NotRecived:'POMPA DALEKO / PUMP FAR',NoGoodData:'ZŁE DANE / BAD DATA',Other:'INNE / OTHER',Low:'ZA NISKO / TOO LOW',High:'ZA WYSOKO / TOO HIGH'};
function licz(){for(const i of['okres_min','jasnosc','odstep_s'])$('o_'+i).textContent=$(i).value;const w=$('skala_wlasna').value=='1';$('wl').hidden=!w;const r=w?$('skala_do').value-$('skala_od').value:350;$('punkt').textContent=r>=40?Math.round(r/8):'?'}
function stan(){$('stan').textContent=S[d.lacze]+(d.lacze=='ok'?(Z[d.status]?' - '+Z[d.status]:''):'');$('cisza').hidden=!d.cisza;$('cisza').textContent='Buzer wyciszony / Buzzer muted: '+d.cisza+' min';$('nieaktywny').hidden=d.prog_niski!==''||d.prog_wysoki!==''}
async function wez(cale){try{const r=await fetch('/dane');d=await r.json();if(cale){for(const e of f.elements)if(e.name&&e.name!='haslo')e.value=d[e.name];$('hinfo').textContent=d.jest_haslo?'Hasło jest zapisane; puste pole go nie zmienia. / A password is stored; leave empty to keep it.':'';licz()}stan()}catch(e){$('stan').textContent='Brak łączności z urządzeniem / Device not responding'}}
const post=(u,b)=>fetch(u,{method:'POST',body:b||new URLSearchParams()});
function wynik(t){$('wynik').hidden=false;$('wynik').textContent=t}
f.addEventListener('input',licz);
let c;$('jasnosc').addEventListener('input',e=>{clearTimeout(c);c=setTimeout(()=>post('/jasnosc',new URLSearchParams({v:e.target.value})),80)});
$('test').onclick=()=>post('/test');$('wycisz').onclick=async()=>{await post('/wycisz');wez()};
f.noValidate=true;f.onsubmit=async e=>{e.preventDefault();try{const r=await(await post('/zapisz',new URLSearchParams(new FormData(f)))).json();if(r.ok){$('haslo').value='';wynik('Zapisano / Saved'+(r.wifi?'. Łączę z Wi-Fi; adres pojawi się na matrycy lub http://cukier.local / Joining Wi-Fi; the address will scroll on the display':''));wez(true)}else wynik('Błąd / Error: '+(N[r.pole]||r.pole))}catch(x){wynik('Nie zapisano, brak łączności / Not saved, no connection')}};
wez(true);setInterval(()=>wez(false),10000);
</script></body></html>)HTML";
