// generated from web/index.html by tools/embed_html.py - do not edit
#pragma once
#include <Arduino.h>
static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RLCD42 Signal K</title>
<style>
:root{--bg:#f3f4f2;--card:#fff;--ink:#1c2321;--mute:#66706c;--line:#d5d9d6;--acc:#0b6e69;--warn:#a33a1f}
*{box-sizing:border-box}
body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--ink)}
header{background:var(--ink);color:#fff;padding:10px 14px;display:flex;flex-wrap:wrap;gap:8px;align-items:center}
header h1{font-size:17px;margin:0;flex:1}
.chip{font-size:12px;padding:2px 8px;border-radius:10px;background:#55605c}
.chip.ok{background:#1f8a5b}.chip.bad{background:var(--warn)}
nav{display:flex;background:#2c3532;overflow-x:auto}
nav button{flex:1;background:none;border:0;color:#cfd6d3;padding:10px 12px;font-size:14px;border-bottom:3px solid transparent;white-space:nowrap}
nav button.on{color:#fff;border-color:#6fd3c7}
main{padding:12px;max-width:900px;margin:auto}
section{display:none}section.on{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px;margin-bottom:10px}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.row>label{min-width:150px;color:var(--mute)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:8px;margin-top:8px}
input,select{font:inherit;padding:6px;border:1px solid var(--line);border-radius:6px;background:#fff;color:var(--ink);max-width:100%}
input[type=text],input[type=password],input[type=number]{width:100%}
.row input,.row select{flex:1;min-width:140px}
button{font:inherit;padding:7px 12px;border:1px solid var(--line);border-radius:6px;background:#fff;color:var(--ink)}
button.pri{background:var(--acc);color:#fff;border-color:var(--acc)}
button.sm{padding:4px 9px}
button.warn{color:var(--warn)}
.num{display:inline-block;min-width:26px;text-align:center;font-weight:700;background:var(--ink);color:#fff;border-radius:5px;padding:2px 4px}
.mute{color:var(--mute);font-size:13px}
#screen{width:100%;max-width:400px;image-rendering:pixelated;border:1px solid var(--ink);display:block;background:#fff}
#keys{display:grid;grid-template-columns:repeat(6,1fr);max-width:400px;gap:2px;margin:4px 0}
#keys button{padding:4px 0;font-size:12px;min-height:28px}
#keys button.sel{background:var(--ink);color:#fff}
table{border-collapse:collapse;width:100%}
td,th{padding:4px;text-align:left;vertical-align:middle}
th{font-size:12px;color:var(--mute);font-weight:600}
td.live{font-variant-numeric:tabular-nums;white-space:nowrap}
.bar{position:sticky;bottom:0;background:var(--bg);padding:10px 0;display:flex;gap:8px;align-items:center;border-top:1px solid var(--line)}
#msg{font-size:13px}
.tw{overflow-x:auto}
@media(max-width:560px){.row>label{min-width:100%}}
</style>
</head>
<body>
<header><h1>RLCD42 Signal K</h1><span id="cWifi" class="chip">WLAN</span><span id="cSk" class="chip">Signal K</span><span id="cVer" class="chip"></span> <a href="/log" class="chip">Log</a></header>
<nav id="tabs">
<button data-t="pages" class="on">Seiten</button><button data-t="values">Werte</button><button data-t="settings">Einstellungen</button><button data-t="net">Netzwerk</button><button data-t="system">System</button>
</nav>
<main>
<section id="pages" class="on">
  <div class="card">
    <img id="screen" alt="Display">
    <div id="keys"></div>
    <div class="row">
      <button class="sm" onclick="btn('key',0)">Seite &#9654;</button>
      <button class="sm" onclick="btn('key',1)">System</button>
      <button class="sm" onclick="btn('boot',0)">Men&uuml;punkt</button>
      <button class="sm" onclick="btn('boot',1)">Ausl&ouml;sen</button>
    </div>
    <div class="row" id="lRow" style="margin:6px 0"><b>Displaylicht</b><button class="sm" id="lBtn" onclick="light('on=toggle')">An/Aus</button><button class="sm" onclick="light('step=-1')">&minus;</button><span id="lTxt" class="mute" style="min-width:70px;text-align:center"></span><button class="sm" onclick="light('step=1')">+</button></div>
    <div class="mute">OBP40: Drehrad bl&auml;ttert durch die Seiten, MENU durch die Men&uuml;punkte, Rad dr&uuml;cken l&ouml;st den gew&auml;hlten Punkt aus, MENU lang zeigt die Systemseite. RLCD42: Rechts (KEY) und Links (BOOT), lang dr&uuml;cken f&uuml;r System bzw. Ausl&ouml;sen. Ohne Tastendruck wird die Auswahl nach 10 s aufgehoben.</div>
  </div>
  <div class="card" id="anchorCard" style="display:none"><b>Anker</b>
    <div id="anchorLocal" style="display:none;margin-top:6px">
      <div class="row"><span>Ankerwache (Ger&auml;t):</span><span id="aLocTxt" class="mute"></span></div>
      <div class="row" style="margin-top:6px"><button class="sm" id="aDrop" onclick="anchor('cmd=drop')">Anker werfen</button><button class="sm warn" id="aRaise" onclick="if(confirm('Anker lichten und Wache beenden?'))anchor('cmd=raise')">Anker lichten</button>
        <span class="mute">Radius</span><button class="sm" onclick="anchor('step=-1')">&minus;</button><span id="aRad" style="min-width:50px;text-align:center"></span><button class="sm" onclick="anchor('step=1')">+</button></div>
      <div class="mute">&bdquo;Anker werfen&ldquo; speichert die aktuelle Position als Ankerpunkt &ndash; am besten dr&uuml;cken, wenn das Boot &uuml;ber dem Anker steht.</div>
    </div>
    <div id="anchorSk" style="display:none;margin-top:10px"><div class="row"><span>Signal-K-Ankeralarm (Plugin):</span><span id="aSkTxt" class="mute"></span></div>
      <div class="row" style="margin-top:6px"><button class="sm" id="aSkDrop" onclick="anchor('src=sk&cmd=drop')">Anker werfen</button><button class="sm warn" id="aSkRaise" onclick="if(confirm('Anker im Signal-K-Plugin lichten?'))anchor('src=sk&cmd=raise')">Anker lichten</button>
        <span class="mute">Radius</span><button class="sm" onclick="anchor('src=sk&step=-1')">&minus;</button><span id="aSkRad" style="min-width:50px;text-align:center"></span><button class="sm" onclick="anchor('src=sk&step=1')">+</button><span id="aSkCmd" class="mute"></span></div>
      <div class="mute">Die Befehle gehen an das Plugin auf dem Signal-K-Server; ist dort die Zugriffskontrolle an, braucht das Ger&auml;t Schreibrecht (Reiter Netzwerk, &bdquo;Zugriff anfordern&ldquo;).</div></div>
    <div class="row" style="margin-top:6px"><button class="sm pri" id="aAck" style="display:none" onclick="anchor('cmd=ack')">Alarm quittieren</button></div>
  </div>
  <div id="pageList"></div>
  <button onclick="addPage()">+ Seite hinzuf&uuml;gen</button>
</section>
<section id="values">
  <div class="card">
    <div class="mute">Jeder Wert verbindet einen Kurznamen mit einem Signal-K-Pfad. Mehrere Pfade mit <b>|</b> trennen (der erste mit Daten gewinnt), Teilwerte eines Objekts mit <b>#</b> (z.&nbsp;B. navigation.position#latitude). Namen mit Pr&auml;fix <b>xdr</b> k&ouml;nnen als Verlaufsdiagramm gezeigt werden; das Pr&auml;fix wird auf dem Display weggelassen.</div>
    <div class="row" style="margin-top:8px"><button onclick="loadPaths()">Pfade vom Signal-K-Server laden</button><span id="pathMsg" class="mute"></span></div>
  </div>
  <div class="card tw"><table id="valTable"></table></div>
  <button onclick="addValue()">+ Wert hinzuf&uuml;gen</button>
  <datalist id="paths"></datalist>
</section>
<section id="settings">
  <div class="card"><b>Anzeige und Einheiten</b><div id="setList"></div></div>
  <div class="card"><b>Gezeiten (Seite Tides)</b>
    <div class="mute">Ein Ort pro Zeile. Am genauesten sind die <b>BSH-Pegel</b> (amtliche Wasserstandsvorhersage mit Windstau, H&ouml;hen &uuml;ber Seekartennull, ca. 5 Tage, 82 Pegel an Nordsee, Elbe, Weser und Ems): unten w&auml;hlen und hinzuf&uuml;gen, Zeile <code>Name; bsh:Kennung</code>. <b>Niederl&auml;ndische Pegel</b> (Rijkswaterstaat, 101 Pegel, astronomische Gezeiten ohne Windstau, H&ouml;hen &uuml;ber NAP, 14 Tage): ebenfalls aus der Liste, Zeile <code>Name; rws:Kennung</code>. F&uuml;r andere Orte <code>Name; Breite; L&auml;nge</code> (Grad mit Dezimalstellen, Norden/Osten positiv): Open-Meteo, Rechenmodell zu mittlerem Meeresspiegel, in Flussm&uuml;ndungen und H&auml;fen ungenau. Bis zu 8 Orte; beides braucht Internet &uuml;ber das Bord-WLAN, das Ger&auml;t speichert die Daten. Dazu kommt automatisch &bdquo;Boot (Signal K)&ldquo;, wenn auf dem Server das Plugin <i>signalk-tides</i> l&auml;uft. Nicht f&uuml;r die Navigation.</div>
    <textarea id="tidePlaces" rows="4" style="width:100%;margin-top:8px;font-family:monospace" onchange="tideChanged()"></textarea>
    <div class="row" style="margin-top:6px"><select id="bshSel" style="flex:1"></select><button class="sm" onclick="addBsh()">Pegel hinzuf&uuml;gen</button></div>
    <div class="mute">BSH-Daten: &copy; Bundesamt f&uuml;r Seeschifffahrt und Hydrographie, Lizenz CC BY 4.0, ohne Gew&auml;hr. Niederl&auml;ndische Daten: Rijkswaterstaat (open data).</div></div>
  <div class="card"><b>Wetter (Seite Forecast)</b>
    <div class="mute">Ein Ort pro Zeile: <code>Name; Breite; L&auml;nge</code> (Grad mit Dezimalstellen, Norden/Osten positiv), bis zu 8 Orte. Dazu kommt automatisch &bdquo;Boot (GPS)&ldquo;, sobald Signal K eine Position liefert. Vorhersage von Open-Meteo (bestes Wettermodell f&uuml;r den Ort, f&uuml;r Deutschland ICON-D2 des DWD), st&uuml;ndlich Wind, B&ouml;en, Richtung, Luftdruck, Temperatur und Regen f&uuml;r 3 Tage; braucht Internet &uuml;ber das Bord-WLAN, Abruf st&uuml;ndlich, das Ger&auml;t speichert die Daten.</div>
    <textarea id="weatherPlaces" rows="3" style="width:100%;margin-top:8px;font-family:monospace" onchange="weatherChanged()"></textarea></div>
  <div class="card"><b>Karte (Seite Map)</b>
    <div class="mute">Die Karte kommt vom <i>Maps Converter</i> der Open Boat Projects (Server rechnet Kartenkacheln mit OpenSeaMap-Seezeichen in ein Schwarzwei&szlig;bild um). Voreingestellt ist der &ouml;ffentliche Server; ein eigener Server (Docker-Image <code>openboatprojects/maps_converter</code>, Port 8080) wird als <code>http://Adresse:8080</code> eingetragen, nur http. Braucht Internet &uuml;ber das Bord-WLAN, eine neue Karte wird geladen, wenn das Boot etwa 25 Pixel vom Bildmittelpunkt weg ist. Nicht f&uuml;r die Navigation.</div>
    <div id="mapList"></div></div>
  <div class="card"><b>Daten f&uuml;r Batterie-, Solar-, Generator- und Wetterseiten</b>
    <div class="mute">Signal-K-Pfade der Messwerte, die das OBP60 von eigenen Sensoren liest.</div><div id="sensList"></div></div>
</section>
<section id="net">
  <div class="card"><b>WLAN</b><div id="wifiList"></div>
    <div class="mute">Ohne Verbindung zum Bord-WLAN &ouml;ffnet das Ger&auml;t ein eigenes WLAN (Name = Ger&auml;tename) unter http://192.168.4.1</div></div>
  <div class="card"><b>Signal-K-Server</b><div id="skList"></div>
    <div class="mute">Adresse leer lassen: der Server wird per mDNS gesucht.</div>
    <div class="row" style="margin-top:8px"><button onclick="skAccess()">Zugriff anfordern</button><span id="skAcc"></span></div>
    <div class="mute">Verlangt der Server eine Anmeldung, fragt das Display von selbst an. In Signal K unter <i>Security &rarr; Access Requests</i> genehmigen, das Token holt sich das Display dann allein. F&uuml;r die Befehle an das Plugin &bdquo;Anchor Alarm&ldquo; dort <i>Read/Write</i> w&auml;hlen.</div></div>
</section>
<section id="system">
  <div class="card"><b>Status</b><div id="statusBox" class="mute"></div></div>
  <div class="card"><b>Konfiguration sichern</b>
    <div class="row" style="margin-top:8px"><button onclick="exportCfg()">Exportieren</button><input type="file" id="impFile" accept=".json" onchange="importCfg(this)"></div></div>
  <div class="card"><b>Firmware-Update</b>
    <form method="POST" action="/update" enctype="multipart/form-data" class="row" style="margin-top:8px"><input type="file" name="firmware" accept=".bin" required><button>Hochladen</button></form></div>
  <div class="card row"><button onclick="post('/api/beep').then(()=>say('Ton gesendet (Lautst\u00e4rke-\u00c4nderungen gelten nach dem Speichern)'))">Testton</button></div>
  <div class="card row"><button onclick="post('/api/restart').then(()=>say('Neustart ...'))">Neustart</button>
    <button class="warn" onclick="if(confirm('Alle Einstellungen löschen?'))post('/api/factory').then(()=>say('Zurückgesetzt, Neustart ...'))">Werkseinstellungen</button></div>
</section>
<div class="bar"><button class="pri" onclick="save()">Speichern &amp; Neustart</button><span id="msg"></span></div>
</main>
<script>
"use strict";
var cfg=null,meta=null,state=null,dirty=false;
var FORMATS=[["formatKnots","Geschwindigkeit (m/s)"],["formatCourse","Kurs/Richtung 0-360 (rad)"],["formatWind","Winkel (rad)"],["formatDepth","Tiefe/Länge (m)"],["mtr2nm","Distanz (m)"],["kelvinToC","Temperatur (K)"],["formatXte","Kursabweichung (m)"],["formatRot","Drehrate (rad/s)"],["formatDop","DOP"],["formatLatitude","Breite"],["formatLongitude","Länge"],["formatDate","Datum"],["formatTime","Uhrzeit"],["formatFixed0","Zahl ohne Nachkomma"],["formatXdr:U:V","Spannung (V)"],["formatXdr:I:A","Strom (A)"],["formatXdr:C:K","Temperatur (K) → °C"],["formatXdr:P:P","Druck (Pa) → hPa"],["formatXdr:H:P","Feuchte (%)"],["formatXdr:V:P","Füllstand (%)"],["formatXdr:V:M","Volumen (l)"],["formatXdr:R:I","Durchfluss (l/min)"],["formatXdr:A:D","Winkel (rad) → Grad"],["formatXdr:T:R","Drehzahl (1/min)"],["formatXdr:G:","Zahl (allgemein)"]];
var SETTINGS=[
 {k:"timeZone",l:"Zeitzone (Stunden zu UTC, Sommerzeit: 2)",n:0.5},
 {k:"speedFormat",l:"Geschwindigkeit",o:["kn","km/h","m/s"]},
 {k:"windspeedFormat",l:"Windgeschwindigkeit",o:["kn","km/h","m/s","bft"]},
 {k:"lengthFormat",l:"Tiefe",o:["m","ft"]},
 {k:"distanceFormat",l:"Distanz",o:["nm","km","m"]},
 {k:"tempFormat",l:"Temperatur",o:["C","F","K"]},
 {k:"dateFormat",l:"Datumsformat",o:["DE","GB","US","ISO"]},
 {k:"valueprecision",l:"Nachkommastellen",o:["1","2"]},
 {k:"smallDecimals",l:"Nachkommastellen kleiner darstellen",b:1},
 {k:"holdvalues",l:"Letzten Wert halten",b:1},
 {k:"statusLine",l:"Kopfzeile anzeigen",b:1},
 {k:"displaycolor",l:"Darstellung",o:["Normal","Inverse"]},
 {k:"displayRotate",l:"Display um 180° drehen",b:1},
 {k:"startWhite",l:"Nach dem Start weißes Bild statt Startseite, bis eine Taste gedrückt wird (gegen Einbrennen)",b:1},
 {k:"keyHide",l:"Kopfzeile und Tastenbeschriftung ausblenden nach Sekunden ohne Tastendruck (0 = nie)",n:1},
 {k:"noGoAngle",l:"Toter Bereich auf den Windseiten: Am-Wind-Winkel in Grad (0 = aus)",n:1},
 {k:"calcTrueWnds",l:"Wahren Wind berechnen, wenn er fehlt",b:1},
 {k:"smoothCharts",l:"Diagramme glätten",b:1},
 {k:"useSimuData",l:"Simulationsdaten anzeigen",b:1},
 {k:"buzzerPower",l:"Lautst\u00e4rke Lautsprecher (0 = aus, 0 bis 100)",n:1},
 {k:"keyBeep",l:"Tastenton",b:1},
 {k:"batteryVoltage",l:"Bordnetz",o:["12V","24V"]},
 {k:"batteryType",l:"Batterietyp",o:["Pb","Gel","AGM","LiFePo4"]},
 {k:"batteryCapacity",l:"Batteriekapazität (Ah)",n:1},
 {k:"batCurrentInvert",l:"Batteriestrom umkehren (Signal K: Entladen negativ)",b:1},
 {k:"solarPower",l:"Solarleistung (W)",n:1},
 {k:"genPower",l:"Generatorleistung (W)",n:1},
 {k:"rollLimit",l:"Krängungsgrenze (Grad)",n:1},
 {k:"rollOffset",l:"Krängung Offset (Grad)",n:0.1},
 {k:"pitchOffset",l:"Trimm Offset (Grad)",n:0.1},
 {k:"homeLAT",l:"Heimathafen Breite (Grad, für Sonnenzeiten ohne GPS)",n:0.00001},
 {k:"homeLON",l:"Heimathafen Länge (Grad)",n:0.00001}];
var SENSORS=[["batteryVoltage","Batterie Spannung"],["batteryCurrent","Batterie Strom"],["solarVoltage","Solar Spannung"],["solarCurrent","Solar Strom"],["generatorVoltage","Generator Spannung"],["generatorCurrent","Generator Strom"],["airTemperature","Lufttemperatur"],["airPressure","Luftdruck"],["airHumidity","Luftfeuchte"],["rotationAngle","Kielwinkel (KeelPosition)"]];
var BSH_GAUGES=[["alte_weser_leuchtturm","Alte Weser","Alte Weser, Leuchtturm"],["amrum_odde","Amrum Odde","Amrum Odde, Amrum"],["belum","Belum","Belum, Oste"],["bensersiel","Bensersiel","Bensersiel"],["borkum_fischerbalje","Borkum","Borkum, Fischerbalje"],["brake","Brake","Brake, Weser"],["bremen_farge","Bremen Farge","Bremen, Farge, Weser"],["bremen_oslebshausen","Bremen Oslebshausen","Bremen, Oslebshausen, Weser"],["bremen_vegesack","Bremen Vegesack","Bremen, Vegesack, Weser"],["bremen_wilhelm-kaisen-bruecke","Bremen Wilhelm-Kaisen-Brücke","Bremen, Wilhelm-Kaisen-Brücke, Weser"],["bremerhaven_alter_leuchtturm","Bremerhaven","Bremerhaven, Weser, Alter Leuchtturm"],["brokdorf","Brokdorf","Brokdorf, Elbe"],["brunsbuettel_ost","Brunsbüttel","Brunsbüttel, Elbe, Ost"],["buesum_schleuse","Büsum","Büsum, Schleuse"],["cuxhaven_steubenhoeft","Cuxhaven","Cuxhaven, Steubenhöft, Elbe"],["dagebuell","Dagebüll","Dagebüll"],["der_strand_hamburger_hallig","Der Strand","Der Strand, Hamburger Hallig"],["dwarsgat","Dwarsgat","Dwarsgat, Unterfeuer"],["eider-sperrwerk_aussenpegel","Eider-Sperrwerk","Eider-Sperrwerk, Außenpegel"],["elsfleth_ohrt","Elsfleth Ohrt","Elsfleth Ohrt, Hunte"],["elsfleth","Elsfleth","Elsfleth, Weser"],["emden_grosse_seeschleuse","Emden","Emden, Ems, Große Seeschleuse"],["foehrer_ley_nord","Föhrer Ley","Föhrer Ley, Nord"],["geesthacht_wehr_unterpegel","Geesthacht","Geesthacht, Elbe, Wehr, Unterpegel"],["glueckstadt","Glückstadt","Glückstadt, Elbe"],["grauerort","Grauerort","Grauerort, Elbe, Reede"],["groede_anleger","Gröde","Gröde, Anleger"],["hamburg_blankenese","Hamburg Blankenese","Hamburg, Blankenese, Elbe, Unterfeuer"],["hamburg_cranz","Hamburg Cranz","Hamburg, Cranz, Este-Sperrwerk, AP"],["hamburg_dove-elbe_einfahrt","Hamburg Dove-Elbe","Hamburg, Dove-Elbe, Elbe, Einfahrt"],["hamburg_harburg","Hamburg Harburg","Hamburg, Harburg, Elbe, Schleuse"],["hamburg_seemannshoeft","Hamburg Seemannshöft","Hamburg, Seemannshöft, Elbe"],["hamburg_st-pauli","Hamburg St. Pauli","Hamburg, St. Pauli, Elbe"],["hamburg_zollenspieker","Hamburg Zollenspieker","Hamburg, Zollenspieker, Elbe"],["harlesiel","Harlesiel","Harlesiel, Hafen"],["helgoland_binnenhafen","Helgoland","Helgoland, Binnenhafen"],["hetlingen","Hetlingen","Hetlingen, Elbe"],["hooge_anleger","Hooge","Hooge, Anleger"],["hooksielplate","Hooksielplate","Hooksielplate"],["husum_schleuse","Husum","Husum, Schleuse"],["hoernum_hafen","Hörnum","Hörnum, Sylt, Hafen"],["jade-weser-port","Jade-Weser-Port","Jade-Weser-Port"],["knock","Knock","Knock, Ems"],["kollmar_kamperreihe","Kollmar","Kollmar, Kamperreihe, Elbe"],["krueckau-sperrwerk_binnenpegel","Krückau-Sperrwerk","Krückau-Sperrwerk, Binnenpegel"],["langeoog_hafeneinfahrt","Langeoog","Langeoog, Hafeneinfahrt"],["leda-sperrwerk_unterpegel","Leda-Sperrwerk","Leda-Sperrwerk, Unterpegel"],["leerort","Leerort","Leerort, Ems"],["leyhoern_leybucht","Leyhörn","Leyhörn, Leybucht"],["list_hafen","List","List, Sylt, Hafen"],["meldorf_sperrwerk_aussenpegel","Meldorf","Meldorf, Sperrwerk, Außenpegel"],["munkmarsch","Munkmarsch","Munkmarsch, Sylt"],["neuwerk_anleger","Neuwerk","Neuwerk, Anleger"],["nordenham","Nordenham","Nordenham, Weser, Unterfeuer"],["norderney_riffgat","Norderney","Norderney, Riffgat"],["oldenburg_drielake","Oldenburg","Oldenburg, Drielake, Hunte"],["osterley","Osterley","Osterley"],["otterndorf","Otterndorf","Otterndorf, Elbe"],["papenburg","Papenburg","Papenburg, Ems"],["pellworm_anleger","Pellworm Anleger","Pellworm, Anleger"],["pellworm_hoogerfaehre","Pellworm Hoogerfähre","Pellworm, Hoogerfähre"],["pinnau-sperrwerk_binnenpegel","Pinnau-Sperrwerk","Pinnau-Sperrwerk, Binnenpegel"],["rechtenfleth","Rechtenfleth","Rechtenfleth, Weser"],["scharhoern_bake_c","Scharhörn","Scharhörn, Bake C"],["scharhoernriff_bake_a","Scharhörnriff","Scharhörnriff, Bake A"],["schillig","Schillig","Schillig"],["schluettsiel","Schlüttsiel","Schlüttsiel"],["schulau","Schulau","Schulau, Elbe"],["spieka_neufeld","Spieka","Spieka, Neufeld"],["spiekeroog","Spiekeroog","Spiekeroog, ehem. Landungsbrücke"],["stadersand","Stadersand","Stadersand, Schwinge"],["strucklahnungshoern","Strucklahnungshörn","Strucklahnungshörn, Nordstrand, AP"],["stoer-sperrwerk_aussenpegel","Stör-Sperrwerk","Stör-Sperrwerk, Außenpegel"],["suederoogsand","Süderoogsand","Süderoogsand"],["wangerooge_hafen","Wangerooge Hafen","Wangerooge, Hafen"],["wangerooge_nord","Wangerooge Langes Riff","Wangerooge, Langes Riff, Nord"],["wangerooge_ost","Wangerooge Ost","Wangerooge, Ost"],["westerland","Westerland","Westerland, Sylt"],["wilhelmshaven_alter_vorhafen","Wilhelmshaven Alter Vorhafen","Wilhelmshaven, Alter Vorhafen"],["wilhelmshaven_neuer_vorhafen_seeschleuse","Wilhelmshaven Neuer Vorhafen","Wilhelmshaven, Neuer Vorhafen, Seeschleuse"],["wittduen_hafen","Wittdün","Wittdün, Amrum, Hafen"],["wyk","Wyk","Wyk, Föhr"]];
var RWS_GAUGES=[["ameland.nes","Ameland, Nes","Ameland, Nes"],["antwerpen.prosperpolder","Antwerpen","Antwerpen, Prosperpolder"],["beerkanaal","Beerkanaal","Beerkanaal"],["beneluxhaven","Beneluxhaven","Beneluxhaven"],["botlek.geulhaven","Botlek Geulhaven","Botlek Geulhaven"],["breskens.veerhaven","Breskens, Veerhaven","Breskens, Veerhaven"],["brouwersdam.brouwershavensegat.2","Brouwersdam Brouwershavense Gat 2","Brouwersdam Brouwershavense Gat 2"],["brouwersdam.brouwershavensegat.8","Brouwersdam Brouwershavense Gat 8","Brouwersdam Brouwershavense Gat 8"],["cadzand.2","Cadzand, 2","Cadzand, 2"],["dalem","Dalem","Dalem"],["delfzijl","Delfzijl","Delfzijl"],["denhelder.marsdiep","Den Helder, Marsdiep","Den Helder, Marsdiep"],["denoever.waddenzee.voorhaven","Den Oever","Den Oever, Waddenzee voorhaven"],["dordrecht.oudemaas.benedenmerwede","Dordrecht Oude Maas","Dordrecht Oude Maas, Beneden Merwede"],["dukegat","Dukegat","Dukegat"],["eemhaven","Eemhaven","Eemhaven"],["eemshaven.haven","Eemshaven, haven","Eemshaven, haven"],["eemshaven.waddenzee","Eemshaven, Waddenzee","Eemshaven, Waddenzee"],["europahaven","Europahaven","Europahaven"],["europoort.harmsenbrug","Europoort, Harmsenbrug","Europoort, Harmsenbrug"],["europoort.hartelbrug","Europoort, Hartelbrug","Europoort, Hartelbrug"],["gatvanborssele","Gat van Borssele","Gat van Borssele"],["gouda.hollandscheijssel","Gouda Hollandsche IJssel","Gouda Hollandsche IJssel"],["hagestein.beneden","Hagestein, beneden","Hagestein, beneden"],["hansweert","Hansweert","Hansweert"],["haringvliet.10","Haringvliet, punt 10","Haringvliet, punt 10"],["harlingen.waddenzee","Harlingen, Waddenzee","Harlingen, Waddenzee"],["hartelkanaal.kuwaitpetroleum","Hartelkanaal","Hartelkanaal, Kuwait Petroleum"],["heesbeen","Heesbeen","Heesbeen"],["heinenoord.goidschalxoord","Heinenoord","Heinenoord, Goidschalxoord"],["hellevoetsluis","Hellevoetsluis","Hellevoetsluis"],["hoekvanholland","Hoek van Holland","Hoek van Holland"],["hoekvanholland.maeslantkering.beneden.noord","Hoek van Holland","Hoek van Holland, Maeslantkering, Beneden, noord"],["holwerd.veersteiger","Holwerd, Veersteiger","Holwerd, Veersteiger"],["huibertgat","Huibertgat","Huibertgat"],["ijgeul.1","IJGeul, 1","IJGeul, 1"],["ijmuiden.buitenhaven","IJmuiden, buitenhaven","IJmuiden, buitenhaven"],["ijmuiden.noordersluis.west","IJmuiden","IJmuiden, noordersluis, west"],["kats.zandkreeksluis","Kats, Zandkreeksluis","Kats, Zandkreeksluis"],["hank.bergschemaas","Keizersveer","Keizersveer"],["kloosterzande.baalhoek","Kloosterzande","Kloosterzande, Baalhoek"],["knock","Knock","Knock"],["kornwerderzand.waddenzee.buitenhaven","Kornwerderzand Waddenzee buitenhaven","Kornwerderzand Waddenzee buitenhaven"],["krammersluizen.west","Krammersluizen west","Krammersluizen west"],["krimpenaandeijssel.hollandscheijssel","Krimpen aan de IJssel","Krimpen aan de IJssel, Hollandsche IJssel"],["krimpenaandelek.lek","Krimpen aan de Lek","Krimpen aan de Lek, Lek"],["lauwersoog.waddenzee","Lauwersoog, Waddenzee","Lauwersoog, Waddenzee"],["lith.beneden","Lith beneden","Lith beneden"],["maassluis","Maassluis","Maassluis"],["maasvlakte.amaliahaven","Maasvlakte Amaliahaven","Maasvlakte Amaliahaven"],["maasvlakte.hartelhaven","Maasvlakte","Maasvlakte, Hartelhaven"],["marollegat","Marollegat","Marollegat"],["mississippihaven","Mississippihaven","Mississippihaven"],["moerdijk","Moerdijk","Moerdijk"],["nieuwestatenzijl.dollard","Nieuwe Statenzijl","Nieuwe Statenzijl, Dollard"],["noordwijk.meetpost","Noordwijk, meetpost","Noordwijk, meetpost"],["oosterschelde.roompotsluis.binnen","Oosterschelde Roompotsluis binnen","Oosterschelde Roompotsluis binnen"],["oosterschelde.roompotsluis.buiten","Oosterschelde Roompotsluis buiten","Oosterschelde Roompotsluis buiten"],["oosterschelde.11","Oosterschelde, 11","Oosterschelde, 11"],["oosterschelde.13","Oosterschelde, 13","Oosterschelde, 13"],["oosterschelde.14","Oosterschelde, 14","Oosterschelde, 14"],["oosterschelde.15","Oosterschelde, 15","Oosterschelde, 15"],["oosterschelde.4","Oosterschelde, 4","Oosterschelde, 4"],["oostmahorn","Oostmahorn","Oostmahorn"],["ossenisse","Ossenisse","Ossenisse"],["parksluis","Parksluis","Parksluis"],["petten.zuid","Petten, zuid","Petten, zuid"],["pogum","Pogum","Pogum"],["rilland.bath","Rilland, Bath","Rilland, Bath"],["rotterdam.dintelhaven","Rotterdam, Dintelhaven","Rotterdam, Dintelhaven"],["rotterdam.nieuwemaas.boerengat","Rotterdam","Rotterdam, Nieuwe Maas, Boerengat"],["rozenburgsesluis.noordzijde","Rozenburgsesluis","Rozenburgsesluis, noordzijde"],["rozenburgsesluis.zuidzijde","Rozenburgsesluis","Rozenburgsesluis, zuidzijde"],["schaarvandenoord","Schaar van de Noord","Schaar van de Noord"],["scheurhaven","Scheurhaven","Scheurhaven"],["scheveningen","Scheveningen","Scheveningen"],["schiermonnikoog.waddenzee","Schiermonnikoog","Schiermonnikoog, Waddenzee"],["schoonhoven","Schoonhoven","Schoonhoven"],["sintannaland.havensteiger","Sint Annaland","Sint Annaland, Haven Steiger"],["spijkenisse.oudemaas","Spijkenisse, Oude Maas","Spijkenisse, Oude Maas"],["stavenisse","Stavenisse","Stavenisse"],["stellendam.buitenhaven","Stellendam","Stellendam, buitenhaven"],["suurhofbrug.noordzijde","Suurhofbrug","Suurhofbrug, noordzijde"],["tennesseehaven","Tennesseehaven","Tennesseehaven"],["terneuzen","Terneuzen","Terneuzen"],["terschelling.noordzee","Terschelling, Noordzee","Terschelling, Noordzee"],["terschelling.west","Terschelling, west","Terschelling, west"],["texel.noordzee","Texel, Noordzee","Texel, Noordzee"],["texel.oudeschild","Texel, Oudeschild","Texel, Oudeschild"],["tholen.bergsediepsluis.buiten","Tholen","Tholen, Bergse Diepsluis, buiten"],["vlaardingen","Vlaardingen","Vlaardingen"],["vlaktevanderaan","Vlakte van de Raan","Vlakte van de Raan"],["vlieland.haven","Vlieland, haven","Vlieland, haven"],["vlissingen","Vlissingen","Vlissingen"],["walsoorden","Walsoorden","Walsoorden"],["werkendam.nieuwemerwede","Werkendam","Werkendam, Nieuwe Merwede"],["westkapelle","Westkapelle","Westkapelle"],["wierumergronden","Wierumergronden","Wierumergronden"],["willemstad.hollandschdiep","Willemstad","Willemstad, Hollandsch Diep"],["yerseke","Yerseke","Yerseke"],["zoutkamp","Zoutkamp","Zoutkamp"]];
var PAGE_HINTS={
 SelectValue:"Ein Wert groß, am Display ausgewählt: Menütaste WERT öffnet die Liste aller Werte des Signal-K-Servers. In der Liste: Links = weiter, Links lang = wählen, Rechts = zurück. Jede Seite dieses Typs merkt sich ihren Wert.",
 AnchorWatch:"Ankerwache, die das Gerät selbst rechnet: Anker werfen und Radius auf der Seite (Menütasten DROP/RAISE, R −, R +) oder oben in der Karte „Anker“. Der Alarm läuft auch, wenn eine andere Seite gezeigt wird; bei Alarm springt das Display auf diese Seite, jede Taste schaltet den Ton ab, bis der Alarm vorbei ist; der nächste Alarm piept wieder.",
 AnchorSignalK:"Ankeralarm des Signal-K-Plugins „Anchor Alarm“ (navigation.anchor.*): Anker werfen/lichten und Radius auf der Seite (DROP/RAISE, R −, R +), oben in der Karte „Anker“ oder in der App des Plugins. Das Gerät piept, wenn der Abstand größer als der Radius ist; jede Taste schaltet den Ton ab, bis der Alarm vorbei ist.",
 Tides:"Gezeiten: Kurve der nächsten 24 Stunden mit Hoch- (HW) und Niedrigwasser (NW) und die nächsten vier Zeiten. Orte unter Einstellungen > Gezeiten; Menütaste ORT wechselt den Ort. Daten: BSH-Pegel, Rijkswaterstaat (Niederlande) oder Open-Meteo. Mit dem Signal-K-Plugin signalk-tides kommt der Ort „Boot“ dazu.",
 Forecast:"Wettervorhersage im Stil der Gezeitenseite: Wind (dick), Böen (dünn), Richtungspfeile, Luftdruck (gestrichelt) und Regen (Balken) für 12/24/48/72 Stunden, darunter Wind jetzt, Wetter, Druck mit Tendenz, je eine Vorhersage für die Hälfte und das Ende des Zeitraums sowie der nächste Auf- und Untergang von Sonne (SA, SU) und Mond (MA, MU). Orte unter Einstellungen > Wetter, dazu „Boot (GPS)“. Menütasten: ORT wechselt den Ort, 12 H/24 H/48 H/72 H den Zeitraum. Daten: Open-Meteo.",
 AnchorMap:"Ankerwache des Geräts (wie AnchorWatch) auf der Karte: Anker in der Mitte, Alarmkreis, Spur der letzten Stunde, Boot mit Steuerkurs; der Maßstab passt sich dem Radius an. Position immer aus Signal K (navigation.position), mit Simulationsdaten die Demo vor Juist. Menütasten DROP/RAISE, R −, R +. Karte vom Maps Converter (Einstellungen > Karte), braucht Internet; ohne Karte bleibt der Kreis mit Spur.",
 Map:"Karte mit der eigenen Position in der Mitte (Kreis) und einem Pfeil bis zu dem Ort, an dem das Boot in 10 Minuten ist (Kurs und Fahrt über Grund, COG/SOG; ohne Fahrt ein kurzer Strich in Richtung des Steuerkurses), Norden oben, Maßstab unten links. Menütasten ZOOM − und ZOOM + (Zoom 8 bis 17). Karte vom Maps Converter (Einstellungen > Karte), braucht Internet. Ohne GPS und mit Simulationsdaten: Demo-Position vor der Hafeneinfahrt Juist.",
 Light:"Displaylicht an GPIO17 (LED-Filament über MOSFET IRF3708): Menütasten ON/OFF, −, +."};
var PAGE_DEFAULTS={PowerHistory:["xdrBatSOC","xdrBatA","xdrSolV"]};
var FLUIDS=["Diesel","Wasser","Grauwasser","Lebendwasser","Öl","Schwarzwasser","Benzin"];
function $(id){return document.getElementById(id)}
function el(tag,attrs,kids){var e=document.createElement(tag);for(var a in attrs||{}){if(a=="text")e.textContent=attrs[a];else if(a.slice(0,2)=="on")e[a]=attrs[a];else if(a=="cls")e.className=attrs[a];else e.setAttribute(a,attrs[a])}(kids||[]).forEach(function(k){e.appendChild(k)});return e}
function say(t,bad){$("msg").textContent=t;$("msg").style.color=bad?"var(--warn)":"var(--mute)"}
function weatherChanged(){cfg.settings.weatherPlaces=$("weatherPlaces").value.split(/\r?\n/).map(function(s){return s.trim()}).filter(function(s){return s}).join("|");touch()}
function tideChanged(){cfg.settings.tidePlaces=$("tidePlaces").value.split(/\r?\n/).map(function(s){return s.trim()}).filter(function(s){return s}).join("|");touch()}
function addBsh(){var v=$("bshSel").value,src=v.split(":")[0],id=v.substring(src.length+1),g=(src=="bsh"?BSH_GAUGES:RWS_GAUGES).filter(function(x){return x[0]==id})[0];var t=$("tidePlaces");t.value=(t.value.trim()?t.value.trim()+"\n":"")+g[1]+"; "+src+":"+g[0];tideChanged()}
function touch(){dirty=true;say("Ungespeicherte Änderungen")}
function get(u){return fetch(u).then(function(r){if(!r.ok)throw new Error(r.status);return r.json()})}
function post(u,body){return fetch(u,{method:"POST",headers:body?{"Content-Type":"application/json"}:{},body:body||""}).then(function(r){if(!r.ok)return r.text().then(function(t){throw new Error(t||r.status)});return r.text()})}
function pageMeta(type){for(var i=0;i<meta.pages.length;i++)if(meta.pages[i].name==type)return meta.pages[i];return null}
function shortName(n){return n.indexOf("xdr")==0?n.slice(3):n}
function sel(options,value,onchange){var s=el("select",{onchange:function(){onchange(s.value)}});var found=false;options.forEach(function(o){var v=Array.isArray(o)?o[0]:o,t=Array.isArray(o)?o[1]:o;var op=el("option",{value:v,text:t});if(v==value){op.selected=true;found=true}s.appendChild(op)});if(!found&&value!==undefined&&value!==null){var op=el("option",{value:value,text:value+" (?)"});op.selected=true;s.appendChild(op)}return s}

// ---- Seiten ----
function renderPages(){
 var box=$("pageList");box.innerHTML="";
 var names=[["","(leer)"]].concat(cfg.values.map(function(v){return [v.name,shortName(v.name)]}));
 var types=meta.pages.map(function(p){return p.name});
 cfg.pages.forEach(function(p,i){
  var m=pageMeta(p.type)||{values:0,fixed:[]};
  p.values=p.values||[];
  while(p.values.length<m.values)p.values.push("");
  var head=el("div",{cls:"row"},[
   el("span",{cls:"num",text:String(i+1)}),
   sel(types,p.type,function(v){p.type=v;p.values=(p.values||[]).slice(0,(pageMeta(v)||{values:0}).values);delete p.options;
    if(PAGE_DEFAULTS[v])p.values=PAGE_DEFAULTS[v].map(function(n){return cfg.values.some(function(x){return x.name==n})?n:""});touch();renderPages()}),
   el("button",{cls:"sm",text:"↑",title:"nach oben",onclick:function(){move(i,-1)}}),
   el("button",{cls:"sm",text:"↓",title:"nach unten",onclick:function(){move(i,1)}}),
   el("button",{cls:"sm",text:"Zeigen",onclick:function(){post("/api/page?n="+i).then(refresh)}}),
   el("button",{cls:"sm warn",text:"✕",title:"löschen",onclick:function(){if(cfg.pages.length>1){cfg.pages.splice(i,1);touch();renderPages()}}})]);
  var card=el("div",{cls:"card"},[head]);
  if(m.values>0){var g=el("div",{cls:"grid"});
   for(var s=0;s<m.values;s++)(function(s){g.appendChild(sel(names,p.values[s],function(v){p.values[s]=v;touch()}))})(s);
   card.appendChild(g)}
  if(p.type=="Fluid"){p.options=p.options||{fluid:"0"};
   card.appendChild(el("div",{cls:"row",style:"margin-top:8px"},[el("label",{text:"Tankinhalt"}),sel(FLUIDS.map(function(f,n){return [String(n),f]}),p.options.fluid,function(v){p.options.fluid=v;touch()})]))}
  if(p.type=="PowerHistory"){p.options=p.options||{range:"4h"};
   card.appendChild(el("div",{cls:"row",style:"margin-top:8px"},[el("label",{text:"Zeitraum beim Start"}),sel([["1h","1 Stunde"],["4h","4 Stunden"],["8h","8 Stunden"],["24h","24 Stunden"]],p.options.range,function(v){p.options.range=v;touch()})]));
   card.appendChild(el("div",{cls:"mute",style:"margin-top:6px",text:"Drei Verlaufsdiagramme, z. B. Ladezustand (BatSOC), Batteriestrom (BatA) und Solarpanel-Spannung (SolV). Die Signal-K-Pfade stehen unter „Werte“. Auf dem Gerät schaltet die erste Menütaste den Zeitraum um. Der Verlauf beginnt nach jedem Neustart leer. Mit \u201eSimulationsdaten anzeigen\u201c (Einstellungen) zeigt die Seite Demowerte mit 4 Stunden Vorlauf."}))}
  if(PAGE_HINTS[p.type])card.appendChild(el("div",{cls:"mute",style:"margin-top:6px",text:PAGE_HINTS[p.type]}));
  if(m.fixed&&m.fixed.length)card.appendChild(el("div",{cls:"mute",style:"margin-top:6px",text:"Feste Werte dieser Seite: "+m.fixed.join(", ")}));
  box.appendChild(card)});
}
function move(i,d){var j=i+d;if(j<0||j>=cfg.pages.length)return;var t=cfg.pages[i];cfg.pages[i]=cfg.pages[j];cfg.pages[j]=t;touch();renderPages()}
function addPage(){if(cfg.pages.length>=meta.maxPages){say("Maximal "+meta.maxPages+" Seiten",1);return}cfg.pages.push({type:"OneValue",values:["SOG"]});touch();renderPages()}

// ---- Werte ----
function renderValues(){
 var t=$("valTable");t.innerHTML="";
 t.appendChild(el("tr",{},[el("th",{text:"Name"}),el("th",{text:"Signal-K-Pfad"}),el("th",{text:"Format"}),el("th",{text:"Faktor"}),el("th",{text:"Aktuell"}),el("th",{})]));
 cfg.values.forEach(function(v,i){
  var name=el("input",{type:"text",value:v.name,size:8,style:"min-width:80px",onchange:function(){var old=v.name;v.name=name.value.trim();cfg.pages.forEach(function(p){(p.values||[]).forEach(function(x,k){if(x==old)p.values[k]=v.name})});touch();renderPages()}});
  var path=el("input",{type:"text",value:v.path,list:"paths",style:"min-width:230px",onchange:function(){v.path=path.value.trim();touch()}});
  var scale=el("input",{type:"number",value:v.scale,step:"any",style:"width:80px",onchange:function(){v.scale=parseFloat(scale.value)||1;touch()}});
  t.appendChild(el("tr",{},[el("td",{},[name]),el("td",{},[path]),el("td",{},[sel(FORMATS,v.format,function(f){v.format=f;touch()})]),el("td",{},[scale]),
   el("td",{cls:"live","data-live":v.name,text:""}),
   el("td",{},[el("button",{cls:"sm warn",text:"✕",onclick:function(){cfg.values.splice(i,1);touch();renderValues();renderPages()}})])]))});
 showLive();
}
function addValue(){cfg.values.push({name:"xdrNeu"+cfg.values.length,path:"",format:"formatXdr:G:",scale:1});touch();renderValues();renderPages()}
function showLive(){if(!state)return;var map={};state.values.forEach(function(v){map[v.name]=v});
 document.querySelectorAll("[data-live]").forEach(function(td){var v=map[td.getAttribute("data-live")];td.textContent=!v?"":(v.valid?v.text+" "+(v.unit||""):"---")})}
function loadPaths(){
 var host=cfg.signalk.host||(state&&state.sk.server?state.sk.server.split(":")[0]:"");var port=cfg.signalk.host?cfg.signalk.port:(state&&state.sk.server?state.sk.server.split(":")[1]:3000);
 if(!host){$("pathMsg").textContent="Server noch nicht bekannt";return}
 $("pathMsg").textContent="lade ...";
 fetch("http://"+host+":"+port+"/signalk/v1/api/vessels/self").then(function(r){return r.json()}).then(function(tree){
  var list=[];(function walk(o,p){if(o===null||typeof o!="object")return;if("value" in o&&p){var v=o.value;if(v!==null&&typeof v=="object"&&!Array.isArray(v)){Object.keys(v).forEach(function(k){if(typeof v[k]=="number")list.push(p+"#"+k)})}else list.push(p);return}Object.keys(o).forEach(function(k){if(k!="meta"&&k!="$source"&&k!="timestamp")walk(o[k],p?p+"."+k:k)})})(tree,"");
  var dl=$("paths");dl.innerHTML="";list.sort().forEach(function(p){dl.appendChild(el("option",{value:p}))});
  $("pathMsg").textContent=list.length+" Pfade gefunden - im Pfadfeld tippen, um sie auszuwählen";
 }).catch(function(e){$("pathMsg").textContent="Nicht erreichbar ("+e.message+")"})
}

// ---- Einstellungen / Netzwerk ----
function field(obj,key,label,kind,opt){
 var input;
 if(kind=="bool"){input=el("input",{type:"checkbox",onchange:function(){obj[key]=input.checked?"true":"false";touch()}});input.checked=String(obj[key])=="true";input.style.flex="0 0 auto";input.style.minWidth="0"}
 else if(kind=="list"){input=sel(opt,obj[key],function(v){obj[key]=v;touch()})}
 else{input=el("input",{type:kind=="pass"?"password":(kind=="num"?"number":"text"),value:obj[key]===undefined?"":obj[key],onchange:function(){obj[key]=kind=="int"?(parseInt(input.value)||0):input.value;touch()}});if(kind=="num")input.step=opt||"any";if(kind=="path")input.setAttribute("list","paths")}
 return el("div",{cls:"row",style:"margin-top:8px"},[el("label",{text:label}),input]);
}
function renderSettings(){
 $("tidePlaces").value=String(cfg.settings.tidePlaces||"").split("|").join("\n");
 $("weatherPlaces").value=String(cfg.settings.weatherPlaces||"").split("|").join("\n");
 var bs=$("bshSel");if(!bs.options.length)[["Deutschland (BSH, mit Windstau, \u00fcber SKN)","bsh",BSH_GAUGES],["Niederlande (Rijkswaterstaat, astronomisch, \u00fcber NAP)","rws",RWS_GAUGES]].forEach(function(grp){var og=document.createElement("optgroup");og.label=grp[0];grp[2].forEach(function(g){var o=document.createElement("option");o.value=grp[1]+":"+g[0];o.textContent=g[2];og.appendChild(o)});bs.appendChild(og)});
 var b=$("setList");b.innerHTML="";
 SETTINGS.forEach(function(s){b.appendChild(s.b?field(cfg.settings,s.k,s.l,"bool"):s.o?field(cfg.settings,s.k,s.l,"list",s.o):field(cfg.settings,s.k,s.l,"num",s.n))});
 var m=$("mapList");m.innerHTML="";
 m.appendChild(field(cfg.settings,"mapServer","Server (osm = direkt von OpenStreetMap)","text"));
 m.appendChild(field(cfg.settings,"mapType","Kartentyp","list",[["1","OpenStreetMap + OpenSeaMap"],["3","Google Street + OpenSeaMap"],["2","Google Hybrid + OpenSeaMap"],["4","Google Terrain + OpenSeaMap"],["5","OpenTopoMap + OpenSeaMap"],["6","Esri + OpenSeaMap"],["9","Free Nautical Charts (deutsche K\u00fcste, l\u00fcckenhaft)"]]));
 m.appendChild(field(cfg.settings,"mapDither","Rasterung (Graustufen zu Schwarzwei\u00df)","list",[["1","Schwellwert (klar, Voreinstellung)"],["2","Floyd-Steinberg"],["3","Ordered"],["4","Atkinson"]]));
 var c=$("sensList");c.innerHTML="";
 SENSORS.forEach(function(s){c.appendChild(field(cfg.sensors,s[0],s[1],"path"))});
 var w=$("wifiList");w.innerHTML="";
 w.appendChild(field(cfg.wifi,"ssid","Bord-WLAN (SSID)","text"));
 w.appendChild(field(cfg.wifi,"pass","Passwort","pass"));
 w.appendChild(field(cfg.wifi,"hostname","Gerätename","text"));
 w.appendChild(field(cfg.wifi,"apPass","Passwort des eigenen WLANs (min. 8 Zeichen)","pass"));
 var k=$("skList");k.innerHTML="";
 k.appendChild(field(cfg.signalk,"host","Adresse (IP oder Name)","text"));
 k.appendChild(field(cfg.signalk,"port","Port","int"));
 k.appendChild(field(cfg.signalk,"token","Token (nur bei Zugriffsschutz, kommt mit der Genehmigung)","pass"));
 k.appendChild(field(cfg.signalk,"period","Aktualisierung (ms)","int"));
 k.appendChild(field(cfg.signalk,"timeout","Wert ungültig nach (s)","int"));
}

// ---- Status / Display ----
var ACCESS={pending:"wartet auf die Genehmigung in Signal K",granted:"genehmigt, Token gespeichert",denied:"in Signal K abgelehnt",disabled:"Der Server nimmt keine Ger\u00e4teanfragen an (Security \u2192 Settings)",nosecurity:"Der Server hat keinen Zugriffsschutz, ein Token ist nicht n\u00f6tig",busy:"In Signal K liegt noch eine alte Anfrage dieses Displays: dort ablehnen, dann neu anfordern",expired:"Anfrage abgelaufen, bitte neu anfordern",failed:"Server nicht erreichbar oder unerwartete Antwort"},skAsked=0;
function skAccess(){skAsked=Date.now();$("skAcc").textContent="Anfrage wird gesendet ...";post("/api/skaccess").catch(function(e){skAsked=0;$("skAcc").textContent="Fehler: "+e.message})}
function showAccess(sk){if(Date.now()-skAsked<4000)return;$("skAcc").textContent=!sk.server&&!sk.access?"Server noch nicht gefunden":ACCESS[sk.access]||(sk.token?"Token vorhanden":"");
 if(sk.token&&!cfg.signalk.token&&sk.access=="granted"&&!tokenSeen){tokenSeen=1;cfg.signalk.token="********";renderSettings()}}
var tokenSeen=0;
function light(q){post("/api/light?"+q).then(function(){setTimeout(refresh,250)})}
function anchor(q){post("/api/anchor?"+q).then(function(){setTimeout(refresh,250)}).catch(function(e){say("Anker: "+e.message,1)})}
var ASTATE={OFF:"aus",WATCH:"Wache","ALARM":"ALARM","NO GPS":"KEIN GPS"};
function anchorText(w){var t=ASTATE[w.state]||w.state;if(w.dist!==undefined)t+=" – Abstand "+Math.round(w.dist)+" m";if(w.radius!==undefined)t+=", Radius "+Math.round(w.radius)+" m";if(w.set)t+=", max. "+Math.round(w.max)+" m";return t}
function showAnchor(a){$("anchorCard").style.display=a?"":"none";if(!a)return;
 $("anchorLocal").style.display=a.local?"":"none";$("anchorSk").style.display=a.signalk?"":"none";
 if(a.local){$("aLocTxt").textContent=anchorText(a.local);$("aRad").textContent=Math.round(a.local.radius)+" m";$("aDrop").style.display=a.local.set?"none":"";$("aRaise").style.display=a.local.set?"":"none"}
 if(a.signalk){$("aSkTxt").textContent=a.signalk.set?anchorText(a.signalk):"kein Anker gesetzt";$("aSkRad").textContent=Math.round(a.signalk.nextRadius)+" m";$("aSkDrop").style.display=a.signalk.set?"none":"";$("aSkRaise").style.display=a.signalk.set?"":"none";$("aSkCmd").textContent=a.signalk.cmd?"Server: "+a.signalk.cmd:""}
 $("aAck").style.display=a.sounding?"":"none";
 $("anchorCard").style.borderColor=a.sounding?"var(--warn)":""}
function btn(b,l){post("/api/button?b="+b+"&long="+l).then(function(){setTimeout(refresh,250)})}
function refresh(){
 return get("/api/state").then(function(s){state=s;
  $("cWifi").className="chip "+(s.wifi.connected?"ok":"bad");$("cWifi").textContent=s.wifi.connected?"WLAN "+s.wifi.ssid:(s.wifi.ap?"eigenes WLAN":"kein WLAN");
  $("cSk").className="chip "+(s.sk.connected?"ok":"bad");$("cSk").textContent="Signal K "+(s.sk.connected?"verbunden":"getrennt");
  $("statusBox").innerHTML="";[["Firmware",s.sys.version],["Laufzeit",Math.floor(s.sys.uptime/3600)+" h "+Math.floor(s.sys.uptime/60)%60+" min"],["IP",s.wifi.ip||"-"],["Signalstärke",s.wifi.rssi+" dBm"],["Signal K",(s.sk.server||"-")+" – "+s.sk.state+" ("+s.sk.rx+" Nachrichten)"],["Freier Speicher",Math.round(s.sys.heap/1024)+" kB"],["Akku",s.sys.battery>2.5?s.sys.battery.toFixed(2)+" V":"nicht vorhanden"],["Sensor an Bord",s.sys.temp===null?"-":s.sys.temp.toFixed(1)+" °C, "+Math.round(s.sys.hum)+" %"]].forEach(function(r){$("statusBox").appendChild(el("div",{text:r[0]+": "+r[1]}))});
  var k=$("keys");k.innerHTML="";s.keys.forEach(function(label,i){var t=(label=="#LEFT"||label=="#RIGHT")?"":label;k.appendChild(el("button",{cls:s.softkey==i+1?"sel":"",text:t,onclick:function(){if(label&&label!="#LEFT"&&label!="#RIGHT")post("/api/softkey?k="+(i+1)).then(function(){setTimeout(refresh,250)})}}))});
  $("lRow").style.display=s.light?"":"none";if(s.light){$("lTxt").textContent=s.light.on?Math.round(s.light.level*100/s.light.levels)+" %":"aus";$("lBtn").textContent=s.light.on?"Ausschalten":"Einschalten"}
  showAnchor(s.anchor);showAccess(s.sk);
  if($("pages").className=="on")$("screen").src="/screen.bmp?t="+Date.now();
  showLive()}).catch(function(){$("cWifi").className="chip bad";$("cWifi").textContent="keine Verbindung"})
}
function save(){
 var names={},bad="";cfg.values.forEach(function(v){if(!v.name)bad="Wert ohne Namen";if(names[v.name])bad="Name doppelt: "+v.name;names[v.name]=1});
 if(bad){say(bad,1);return}
 say("Speichere ...");
 post("/api/config",JSON.stringify(cfg)).then(function(){dirty=false;say("Gespeichert. Das Gerät startet neu ...");setTimeout(function(){location.reload()},9000)}).catch(function(e){say("Fehler: "+e.message,1)})
}
function exportCfg(){var a=el("a",{href:URL.createObjectURL(new Blob([JSON.stringify(cfg,null,1)],{type:"application/json"})),download:"rlcd42-config.json"});document.body.appendChild(a);a.click();a.remove()}
function importCfg(inp){var f=inp.files[0];if(!f)return;var r=new FileReader();r.onload=function(){try{var c=JSON.parse(r.result);if(!c.pages||!c.values)throw new Error("keine RLCD42-Konfiguration");c.wifi=cfg.wifi;cfg=c;cfg.settings=cfg.settings||{};cfg.sensors=cfg.sensors||{};cfg.signalk=cfg.signalk||{};renderAll();touch();say("Importiert (WLAN-Daten unverändert) - zum Übernehmen speichern")}catch(e){say("Import fehlgeschlagen: "+e.message,1)}};r.readAsText(f)}
function renderAll(){renderPages();renderValues();renderSettings()}
$("tabs").onclick=function(e){var t=e.target.getAttribute("data-t");if(!t)return;document.querySelectorAll("nav button").forEach(function(b){b.className=b==e.target?"on":""});document.querySelectorAll("section").forEach(function(s){s.className=s.id==t?"on":""});if(t=="pages")refresh()};
window.onbeforeunload=function(){return dirty?"Ungespeicherte Änderungen":undefined};
Promise.all([get("/api/config"),get("/api/meta")]).then(function(r){cfg=r[0];meta=r[1];$("cVer").textContent="v"+meta.version;renderAll();refresh();setInterval(refresh,2000)}).catch(function(e){say("Gerät nicht erreichbar: "+e.message,1)});
</script>
</body>
</html>
)HTML";
