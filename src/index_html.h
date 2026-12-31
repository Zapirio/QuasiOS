// The home page of QuasiOS, served by the NAS process (single page, from flash): the
// files, plus Apps (opens the other processes and the apps inside the NAS) and Settings.
// Flow: tap a folder to open it, tap a file for its actions (bottom sheet),
// the "+" button for the current folder (upload, new folder, paste, permissions).
// Board-screen controls and settings open as sheets from the header.
#pragma once

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#000800"><title>QuasiPC</title><style>
:root{--acc:#00ff41;--fg:#d6ffe0;--bg:#000800;--card:#041204;--line:#0c3014;--mut:#5f9a6c;--red:#ff5a5a}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
button,input,select{font:inherit;color:inherit}
.wrap{max-width:760px;margin:0 auto;padding:0 14px 110px}
.hide{display:none!important}.mut{color:var(--mut)}.mono{font-family:ui-monospace,Menlo,Consolas,monospace}
header{position:sticky;top:0;z-index:5;background:color-mix(in srgb,var(--bg) 90%,transparent);-webkit-backdrop-filter:blur(8px);backdrop-filter:blur(8px);display:flex;align-items:center;gap:5px;
 margin:0 -14px;padding:10px 14px;border-bottom:1px solid var(--line)}
.brand{flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-family:ui-monospace,Menlo,monospace;font-weight:700;font-size:1.25em;color:var(--fg);letter-spacing:.5px}.brand b{color:var(--acc)}
header .ib{height:44px;min-width:44px;padding:0 10px;font-size:1.3em;border-radius:14px}#userbtn{font-size:1.1em}#userbtn .un{font-size:.82em}
header .don{border-color:#ff4f8b;color:#ff4f8b}header .don em{font-style:normal;font-weight:600;font-size:.7em}
@media(max-width:460px){header .don em,#userbtn .un{display:none}}
.soc{display:flex;flex-wrap:wrap;justify-content:center;gap:10px;margin:30px 0 6px}
.soc a{display:inline-flex;gap:7px;align-items:center;padding:9px 15px;border:1px solid var(--line);border-radius:22px;color:var(--mut);text-decoration:none;font-size:.9em}
.soc a:hover{color:var(--acc);border-color:var(--acc)}.soc a span{font-size:1.15em}.made{text-align:center;color:var(--mut);font-size:.75em;opacity:.7}
.ib{background:none;border:1px solid var(--line);border-radius:12px;height:42px;min-width:42px;padding:0 12px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center;gap:6px;color:var(--fg);text-decoration:none}
.ib:hover{border-color:var(--acc)}
.seg{display:flex;background:var(--card);border-radius:12px;padding:4px;gap:4px}
.seg button{flex:1;border:0;background:none;padding:10px;border-radius:9px;cursor:pointer;color:var(--mut);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.seg button.on{background:var(--line);color:var(--acc);font-weight:600}
.usage{margin:10px 2px 4px;font-size:.85em;color:var(--mut)}
.meter{height:6px;background:var(--card);border-radius:3px;overflow:hidden;margin-top:5px}.meter i{display:block;height:100%;background:var(--acc)}
.crumb{display:flex;flex-wrap:wrap;align-items:center;gap:2px;margin:12px 0 8px;font-size:.95em}
.upb{display:flex;align-items:center;gap:10px;width:100%;margin:12px 0 0;padding:0 16px;height:50px;border:2px solid var(--acc);border-radius:14px;background:color-mix(in srgb,var(--acc) 14%,transparent);color:var(--acc);font-weight:700;font-size:1.05em;cursor:pointer;text-align:left;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}
.upb b{font-size:1.4em;line-height:1}.btn.bclose{display:block;width:100%;margin:18px 0 4px;height:48px;background:var(--red);color:#000;font-weight:700;font-size:1.05em}.upb:active{filter:brightness(1.2)}
.crumb a{color:var(--acc);cursor:pointer;padding:4px 6px;border-radius:6px}.crumb a:hover{background:var(--card)}.crumb span{color:var(--mut)}
.warn{display:flex;gap:10px;align-items:center;background:#2a1d08;border:1px solid #6a4a10;color:#ffd27a;border-radius:12px;padding:10px 12px;margin:8px 0;font-size:.9em}
.warn b{flex:1;font-weight:400}.warn button{background:#6a4a10;border:0;border-radius:8px;padding:6px 10px;color:inherit;cursor:pointer}
.list{background:var(--card);border-radius:14px;overflow:hidden}
.row{display:flex;align-items:center;gap:12px;padding:12px 14px;border-bottom:1px solid var(--line);cursor:pointer;user-select:none}
.row:last-child{border:0}.row:hover{background:color-mix(in srgb,var(--acc) 7%,transparent)}
.row .ic{font-size:1.35em;width:1.6em;text-align:center}.row .nm{flex:1;min-width:0;word-break:break-word}
.row .sz{color:var(--mut);font-size:.82em;white-space:nowrap}.row .more{color:var(--mut);font-size:1.3em;padding:0 4px}
.row .ic.th{width:44px;height:44px;border-radius:8px;overflow:hidden;display:flex;align-items:center;justify-content:center;flex:none}
.row .ic img{width:100%;height:100%;object-fit:cover;pointer-events:none}
#list .row{-webkit-touch-callout:none;-webkit-user-select:none}
.trow{display:flex;align-items:center;gap:10px;padding:10px 0;border-bottom:1px solid var(--line)}.trow .ic{font-size:1.3em;width:1.5em;text-align:center}
.trow .tn{flex:1;min-width:0}.trow b{font-weight:500;display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.trow small{color:var(--mut);font-size:.8em}.trow .btn{padding:8px 11px}
.row .ck{display:none;width:22px;height:22px;border-radius:7px;border:2px solid var(--mut);flex:none;align-items:center;justify-content:center;color:#000;font-weight:700;font-size:.8em}
.selm .row .ck{display:flex}.selm .row .more{display:none}
.row.sel{background:color-mix(in srgb,var(--acc) 18%,transparent)}.row.sel .ck{background:var(--acc);border-color:var(--acc)}.row.sel .ck::after{content:"\2713"}
.ltool{display:flex;gap:8px;justify-content:flex-end;margin:0 0 8px;flex-wrap:wrap}
.lfind{display:flex;gap:8px;margin:0 0 8px}.lfind input{flex:1;min-width:0;height:42px;padding:0 12px}.lfind select{width:auto;height:42px;padding:0 8px}
.found{color:var(--mut);font-size:.85em;margin:0 2px 8px}
.ltool button{background:none;border:1px solid var(--line);border-radius:10px;height:38px;padding:0 12px;cursor:pointer;color:var(--mut);font-size:.9em}
.ltool button.on{border-color:var(--acc);color:var(--acc)}
.list.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(92px,1fr));gap:6px;padding:6px}
.grid .row{flex-direction:column;align-items:stretch;gap:4px;padding:6px;border:0;border-radius:10px;position:relative;min-width:0}
.grid .row .ic,.grid .row .ic.th{min-width:0;width:100%;height:auto;aspect-ratio:1;font-size:2.6em;display:flex;align-items:center;justify-content:center;border-radius:8px;overflow:hidden}
.grid .row .nm{font-size:.78em;text-align:center;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;word-break:normal}
.grid .row .sz,.grid .row .more{display:none}.grid .row .ck{position:absolute;top:10px;left:10px;background:#000a}.grid .row.sel .ck{background:var(--acc)}
.grid .empty{grid-column:1/-1}
.selbar{width:min(640px,calc(100% - 28px))}@media(min-width:800px){.selbar{left:calc(50vw - 320px)}}
.empty{padding:40px 16px;text-align:center;color:var(--mut)}
.fab{position:fixed;right:max(18px,calc(50vw - 362px));bottom:22px;width:60px;height:60px;border-radius:30px;border:0;background:var(--acc);color:#000;font-size:2em;line-height:1;cursor:pointer;box-shadow:0 6px 20px #000a;z-index:6}
.clipbar{position:fixed;left:14px;bottom:22px;width:min(540px,calc(100% - 110px));background:var(--card);border:1px solid var(--acc);border-radius:14px;padding:8px 10px;display:flex;align-items:center;gap:8px;z-index:6;font-size:.9em}
@media(min-width:800px){.clipbar{left:calc(50vw - 366px)}}
.clipbar span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.btn{background:var(--line);border:0;border-radius:10px;padding:10px 14px;cursor:pointer;color:var(--fg);text-decoration:none;display:inline-block}
.btn.pri{background:var(--acc);color:#000;font-weight:600}.btn.dan{background:var(--red);color:#000;font-weight:600}.btn:disabled{opacity:.4}
.toast{position:fixed;left:50%;transform:translateX(-50%);top:14px;width:max-content;max-width:calc(100% - 28px);background:#000;border:1px solid var(--acc);border-radius:12px;padding:10px 16px;z-index:30;font-size:.92em;box-shadow:0 6px 20px #000a}
.toast.err{border-color:var(--red);color:#ffb0b0}.toast progress{display:block;width:100%;min-width:200px;margin-top:6px;accent-color:var(--acc)}
/* sheets: bottom sheet on phones, centred dialog on wide screens */
.back{position:fixed;inset:0;background:#000b;z-index:20;display:flex;align-items:flex-end;justify-content:center}
.sheet{background:var(--card);width:100%;max-width:560px;max-height:88vh;overflow:auto;border-radius:20px 20px 0 0;padding:8px 16px calc(18px + env(safe-area-inset-bottom));border:1px solid var(--line);border-bottom:0}
@media(min-width:700px){.back{align-items:center}.sheet{border-radius:18px;border-bottom:1px solid var(--line)}}
.sheet .grab{width:40px;height:4px;border-radius:2px;background:var(--line);margin:4px auto 10px}
.sheet h2{font-size:1.05em;margin:0 0 4px;display:flex;align-items:center;gap:10px;word-break:break-word}.sheet h2 .x{margin-left:auto;background:var(--red);color:#000;border:0;font-weight:700;font-size:1em;height:42px;padding:0 14px;border-radius:12px;white-space:nowrap}.sheet h2 .x::after{content:" Close"}.sheet h2 .x:active{filter:brightness(1.15)}
.sheet h3{font-size:.78em;text-transform:uppercase;letter-spacing:1px;color:var(--mut);margin:18px 0 8px}
.sub{color:var(--mut);font-size:.85em;margin-bottom:8px}
.act{display:flex;align-items:center;gap:14px;width:100%;background:none;border:0;border-radius:12px;padding:13px 10px;cursor:pointer;text-align:left;font-size:1em}
.act:hover{background:var(--line)}.act .ic{width:1.5em;text-align:center;font-size:1.2em}.act.dan{color:var(--red)}
.field{display:flex;flex-direction:column;gap:5px;margin:8px 0;font-size:.85em;color:var(--mut)}
input,select{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:11px;color:var(--fg);width:100%;min-width:0}
input:focus,select:focus{outline:none;border-color:var(--acc)}
input[type=range]{padding:0;accent-color:var(--acc);border:0;background:none}
input[type=radio]{width:auto;accent-color:var(--acc);margin-top:4px}
.two{display:grid;grid-template-columns:1fr 1fr;gap:8px}.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}.btns .btn{flex:1}
.opt{display:flex;gap:10px;align-items:flex-start;padding:10px;border:1px solid var(--line);border-radius:12px;margin:6px 0;cursor:pointer}
.opt b{display:block;font-weight:600}.opt small{color:var(--mut)}
.tabs{display:flex;gap:6px;overflow-x:auto;margin:6px 0 4px}.tabs button{border:1px solid var(--line);background:none;border-radius:20px;padding:7px 14px;cursor:pointer;white-space:nowrap;color:var(--mut)}
.tabs button.on{border-color:var(--acc);color:var(--acc)}
.sw{display:flex;gap:10px;flex-wrap:wrap}.sw button{width:40px;height:40px;border-radius:20px;border:3px solid var(--card);outline:2px solid transparent;cursor:pointer}.sw button.on{outline-color:var(--fg)}
.remote{display:grid;grid-template-columns:repeat(6,1fr);gap:6px}.remote .btn{padding:12px 4px;font-size:1.1em}
.urow{display:flex;align-items:center;gap:6px;padding:8px 0;border-bottom:1px solid var(--line)}.urow b{flex:1;font-weight:500;word-break:break-all}.urow select{width:auto}
.crow{padding:10px 0;border-bottom:1px solid var(--line)}.crow b{font-weight:500}.crow small{display:block;color:var(--mut);font-size:.8em}
.crow .you{color:var(--acc);font-size:.75em;border:1px solid var(--acc);border-radius:6px;padding:0 5px;margin-left:6px}
.prow{display:flex;align-items:center;gap:8px;padding:6px 0}.prow span{flex:1}.prow select{width:auto;max-width:65%}
code{color:var(--acc);word-break:break-all;font-size:.9em}
.help{font-size:.85em;color:var(--mut);line-height:1.5}
#viewer{position:fixed;inset:0;background:#000;z-index:15;display:flex;flex-direction:column}
#viewer .vb{display:flex;align-items:center;gap:8px;padding:10px;background:var(--card)}
#vname{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#vbody{flex:1;overflow:auto;display:flex;align-items:center;justify-content:center}
#vbody video,#vbody img{max-width:100%;max-height:100%}#vbody iframe{width:100%;height:100%;border:0;background:#fff}
#vbody pre{white-space:pre-wrap;word-break:break-word;align-self:flex-start;width:100%;margin:0;padding:14px;font-size:.9em}
.vnav{position:absolute;top:50%;transform:translateY(-50%);width:50px;height:76px;border:0;border-radius:14px;background:#0009;color:#fff;font-size:2.6em;line-height:1;cursor:pointer;z-index:2}
#vprev{left:8px}#vnext{right:8px}
#viewer.slide .vb,#viewer.slide .vnav{opacity:0;pointer-events:none;transition:opacity .4s}#viewer.slide.ctl .vb,#viewer.slide.ctl .vnav{opacity:1;pointer-events:auto}
#viewer.slide #vbody img{animation:sfade .6s ease}@keyframes sfade{from{opacity:.2}to{opacity:1}}
#vsl{position:absolute;left:50%;bottom:16px;transform:translateX(-50%);background:#000b;border-radius:12px;padding:6px 14px;font-size:.85em;color:var(--mut);pointer-events:none;z-index:3}
.itab{width:100%;border-collapse:collapse;margin:6px 0 4px;font-size:.92em}.itab td{padding:7px 4px;border-bottom:1px solid var(--line);vertical-align:top}
.itab td:first-child{color:var(--mut);width:34%;white-space:nowrap}.itab a{color:var(--acc)}.vnav:disabled{opacity:.15;cursor:default}#vcnt{color:var(--mut);font-size:.85em;white-space:nowrap}
#vbody .vph{width:100%;height:100%;object-fit:contain;filter:blur(3px);opacity:.7}
#vbody .vload{position:absolute;bottom:18px;left:50%;transform:translateX(-50%);background:#000b;border-radius:10px;padding:6px 12px;font-size:.85em;color:var(--mut)}
.drop{outline:2px dashed var(--acc);outline-offset:-6px}
.acat{font-size:.78em;text-transform:uppercase;letter-spacing:1px;color:var(--mut);margin:16px 2px 8px;display:flex;align-items:center;gap:6px}
.agb{margin-left:auto;display:flex;gap:4px}.agb button{background:var(--bg);border:1px solid var(--line);color:var(--fg);border-radius:8px;padding:2px 8px;cursor:pointer}.agb button:disabled{opacity:.35}
.asrch{width:100%;margin-top:6px}.atile.aed{border-style:dashed}.atile .astar{position:absolute;top:5px;left:8px;color:#ffc83d;font-size:1.05em}#aorgb.on{color:var(--acc,#3d8bff)}
.agrid{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:10px}
.atile{background:var(--bg);border:1px solid var(--line);border-bottom:3px solid var(--c);border-radius:16px;padding:14px 6px 12px;cursor:pointer;display:flex;flex-direction:column;align-items:center;gap:6px;text-align:center}
.atile:hover{border-color:var(--c)}.atile .aic{font-size:2.3em;line-height:1}.atile b{font-weight:600;font-size:.92em;line-height:1.2}
.ainfo{text-align:center;padding:6px 4px 2px}.ainfo .aic{font-size:3.4em;line-height:1.1}.ainfo h2{justify-content:center;font-size:1.3em;margin:8px 0}
.ainfo p{font-size:1.05em;line-height:1.5;margin:6px 0 4px}.ainfo .note{font-size:.88em;color:var(--mut)}
.atile{position:relative}
#appbtn{position:relative}#appbtn.alert::after{content:'';position:absolute;top:5px;right:5px;width:10px;height:10px;border-radius:5px;background:#ff5a5a;box-shadow:0 0 0 2px var(--bg)}.atile .sdt{position:absolute;top:6px;right:7px;font-size:.62em;font-weight:700;color:var(--mut);border:1px solid var(--line);border-radius:6px;padding:0 4px}
.perms{text-align:left;background:var(--bg);border:1px solid var(--line);border-radius:12px;padding:10px 14px;margin:10px 0;font-size:.92em}.perms li{margin:3px 0}.perms ul{margin:6px 0 0;padding-left:20px}
.inst{display:flex;flex-direction:column;gap:10px;margin:12px 0}
.sdl{display:flex;flex-direction:column;gap:6px;margin:8px 0;max-height:55vh;overflow:auto}.sdr{padding:11px 12px;border:1px solid var(--line);border-radius:10px;cursor:pointer;background:var(--bg)}.sdr:hover{border-color:var(--acc)}
#launch{position:fixed;inset:0;background:#000;z-index:50;overflow:hidden}
#launch .mq{position:absolute;left:0;top:42%;white-space:nowrap;font:700 3.2em ui-monospace,Menlo,monospace;color:var(--acc);animation:mq 2.2s linear infinite}
#launch p{position:absolute;width:100%;text-align:center;top:60%;color:var(--mut)}
@keyframes mq{from{transform:translateX(100vw)}to{transform:translateX(-100%)}}
.hgrid{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin:16px 0 4px}
.todoc{margin:12px 0 0;padding:12px 14px;border:1px solid var(--line);border-left:4px solid #ffd400;border-radius:16px;cursor:pointer}.todoc h4{margin:0 0 6px;font-size:.78em;text-transform:uppercase;letter-spacing:1px;color:#ffd400}
.tdr{display:flex;justify-content:space-between;align-items:baseline;gap:12px;padding:5px 0;border-top:1px solid var(--line)}.tdr:first-of-type{border:0}.tdr span{word-break:break-word}.tdr b{white-space:nowrap;font-size:.85em;color:var(--mut)}.tdr b.late{color:#ff5a5a}.tdr b.now{color:#ffd400}
.htile{position:relative;display:flex;flex-direction:column;align-items:flex-start;gap:4px;min-height:150px;padding:16px;border:1px solid var(--line);border-top:4px solid var(--c);border-radius:18px;background:var(--card);cursor:pointer;text-align:left}
.htile:active{filter:brightness(1.25)}.htile .hi{font-size:2.1em;line-height:1.1;color:var(--c)}.htile b{font-size:1.25em;color:var(--c);margin-top:auto}.htile small{color:var(--mut);font-size:.8em;line-height:1.3}
#appbtn.alert::after{top:12px;right:12px;width:14px;height:14px;border-radius:7px}
.shop{display:flex;align-items:center;justify-content:center;gap:10px;margin:30px 0 14px;padding:16px;border-radius:16px;background:#ffd60a;color:#000;font-weight:800;font-size:1.15em;text-decoration:none;box-shadow:0 0 18px #ffd60a55}
.shop span{font-size:1.3em}.shop:active{filter:brightness(1.1)}
.soc{margin-top:0}.soc a.tg{color:#2aabee;border-color:#2aabee}.soc a.don{color:#ff4f8b;border-color:#ff4f8b}
.pchips{display:inline-flex;gap:4px;margin-right:4px}.pchip{border:1px solid var(--line);background:none;color:var(--mut);border-radius:9px;padding:6px 9px;font-size:.8em;cursor:pointer}
.pchip.on{border-color:var(--acc);color:var(--acc);font-weight:700;background:color-mix(in srgb,var(--acc) 12%,transparent)}
.aic img{width:1.15em;height:1.15em;object-fit:contain;border-radius:22%;vertical-align:middle}
</style></head><body>
<div class="wrap" id="app">
<header><div class="brand">Quasi<b>PC</b></div>
<button class="ib" id="userbtn" onclick="userBtn()"></button></header>

<div id="warns"></div>
<div id="vhome"><div id="todoc" class="todoc hide" onclick="launchApp({id:'checklist',name:'To Do',color:'#ffd400'})" title="Open To Do"></div><div class="hgrid">
<button class="htile" style="--c:#00ff41" onclick="goFiles()"><span class="hi">&#128193;</span><b>Files</b><small id="hfs">microSD and internal memory</small></button>
<button class="htile hide" id="appbtn" style="--c:#ffb000" onclick="openApps()"><span class="hi">&#9638;</span><b>Apps</b><small>Open an app, install new ones</small></button>
<button class="htile lcd" style="--c:#33aaff" onclick="openMon()"><span class="hi">&#128421;</span><b>Screen</b><small>The board's screen: theme, logo, what it shows</small></button>
<button class="htile hide" id="setbtn" style="--c:#c77dff" onclick="openSet()"><span class="hi">&#9881;</span><b>Settings</b><small>Wi-Fi, accounts, devices</small></button>
</div></div>
<div id="vfiles" class="hide">
<button class="upb" id="homeb" onclick="goHome()"><b>&#8592;</b> Home</button>
<div class="seg"><button id="t0" onclick="setStore(0)">microSD</button><button id="t1" onclick="setStore(1)">Internal</button></div>
<div class="usage" id="usage"></div>
<button class="upb hide" id="upb" onclick="cd(D.replace(/\/[^/]+$/,'')||'/')"></button>
<div class="crumb" id="crumb"></div>
<div class="lfind"><input id="q" type="search" placeholder="&#128269; Search this folder" oninput="render()" autocomplete="off">
<select id="sort" onchange="setSort(this.value)" title="Order"><option value="name">Name A-Z</option><option value="-name">Name Z-A</option><option value="-t">Newest</option><option value="t">Oldest</option><option value="-s">Largest</option><option value="s">Smallest</option><option value="type">Type</option></select></div>
<div class="found hide" id="found"></div>
<div class="ltool"><button id="selb" onclick="selMode(!SELM)">&#9745; Select</button><button id="gridb" onclick="setGrid(!GRID)">&#9638; Grid</button><button onclick="trashSheet()" title="Trash">&#128465; Trash</button></div>
<div class="list" id="list"></div>
<button class="upb" onclick="goHome()"><b>&#8592;</b> Home</button>
</div>
<footer id="foot"><a class="shop" href="https://www.zapirio.com/esp32-shop/" target="_blank" rel="noopener"><span>&#128722;</span>Shop: ESP32 boards and gadgets</a>
<div class="soc"><a class="tg" href="https://t.me/zapirio" target="_blank" rel="noopener"><span>&#9992;</span>Telegram</a>
<a class="don" href="https://brev.link/donation" target="_blank" rel="noopener"><span>&#10084;</span>Donate</a></div>
<div class="made">QuasiPC &middot; QuasiOS</div></footer>
</div>

<button class="fab hide" id="fab" onclick="folderSheet()" title="Add">+</button>
<div class="clipbar hide" id="clipbar"><span id="cliptxt"></span>
<button class="btn pri" id="pastebtn" onclick="paste()">Paste here</button><button class="btn" onclick="CB=null;clipBar()">&#10005;</button></div>
<div class="clipbar selbar hide" id="selbar"><span id="seltxt"></span><button class="btn" id="selall" onclick="selAll()">All</button>
<button class="btn pri" id="selact" onclick="selSheet()">Actions</button><button class="btn" onclick="selMode(0)" title="Done">&#10005;</button></div>
<input type="file" id="up" multiple hidden onchange="upload(this.files)">

<div class="back hide" id="back" onclick="if(event.target==this)closeSheet()"><div class="sheet" id="sheet"></div></div>
<div id="toast" class="toast hide"></div>
<div id="launch" class="hide"><div class="mq" id="lname"></div><p id="lmsg"></p></div>

<div id="viewer" class="hide"><div class="vb"><button class="ib" onclick="closeV()" title="Back">&#8592;</button><span id="vname"></span><span id="vcnt"></span>
<button class="ib hide" id="vplay" onclick="slideToggle()" title="Slideshow">&#9654;</button><button class="ib hide" id="vinfo" onclick="photoInfo(VP)" title="Info">&#9432;</button>
<button class="ib" onclick="vMenu()" title="More">&#8942;</button></div><div id="vbody"></div><div id="vsl" class="hide"></div>
<button class="vnav hide" id="vprev" onclick="vstep(-1)" title="Previous">&#8249;</button><button class="vnav hide" id="vnext" onclick="vstep(1)" title="Next">&#8250;</button></div>

<!-- static sheet contents, moved into #sheet while open -->
<div class="hide" id="tplMon">
<h2>Board screen<button class="ib x" onclick="closeSheet()">&#10005;</button></h2>
<p class="help hide" id="einknote">E-ink screen: it shows one QuasiOS logo and stays still, using no power. Choose the logo below. While an app is open, the screen shows its name.</p>
<div class="remote" id="remote"><button class="btn" onclick="post('/api/page?d=-1')" title="Previous page">&#9664;</button>
<button class="btn" onclick="post('/api/home')" title="Home">&#8962;</button><button class="btn" onclick="post('/api/page?d=1')" title="Next page">&#9654;</button>
<button class="btn" onclick="post('/api/anim?k=0')" title="Cat eyes">&#128049;</button><button class="btn" onclick="post('/api/anim?k=1')" title="Dinosaur">&#129430;</button><button class="btn" onclick="post('/api/anim?k=2')" title="QuasiOS logo">&#10024;</button></div>
<div id="mondisp"><h3>Display</h3>
<div class="prow"><span>Screen</span><button class="btn" id="pwr" onclick="power()">Turn off</button></div>
<div class="prow"><span>Turn off after</span><select id="aof" onchange="scr('aof='+this.value)"><option value="0">Auto</option><option value="1">Never</option>
<option value="2">30 seconds</option><option value="3">1 minute</option><option value="4">2 minutes</option><option value="5">5 minutes</option><option value="6">10 minutes</option></select></div>
<p class="help" id="aofh"></p>
<div class="prow"><span>Time and date</span><select id="clk" onchange="scr('clk='+this.value)"><option value="0">Off</option><option value="1">Show</option></select></div>
<p class="help" id="clkh"></p>
<div class="prow"><span>Sound waves</span><select id="viz" onchange="scr('viz='+this.value)"><option value="0">Bars</option><option value="1">Line</option><option value="2">Off</option></select></div>
<p class="help">While an app plays sound (Radio, Voice Notes...), its screen shows it moving. Bars or a line; only on a colour screen.</p>
<div class="prow"><span>Brightness</span><b id="briv"></b></div><input type="range" id="bri" min="5" max="100" oninput="bright(this.value)">
<div class="prow"><span>Blue-light filter</span><select id="flt" onchange="scr('flt='+this.value)">
<option value="0">Off</option><option value="1">On (strong)</option><option value="2">Monochrome photos</option></select></div>
<h3>Colour</h3><div class="sw" id="themes"></div></div>
<div class="prow" id="fliprow"><span>Upside down</span><button class="btn" onclick="flipLcd()">&#8635; Turn 180&deg;</button></div>   <!-- outside "Display": e-ink screens can be turned too -->
<h3>Intro logos</h3><div class="sub">Shown at power-on and now and then between the pages, at random. Choose one to see it now.</div>
<div id="logos"></div><button class="btn bclose" onclick="closeSheet()">&#10005; Close</button></div>

<div class="hide" id="tplSet">
<h2>Settings<button class="ib x" onclick="closeSheet()">&#10005;</button></h2>
<div class="tabs"><button data-t="net" onclick="stab('net')">Wi-Fi</button><button data-t="cli" onclick="stab('cli');clients()">Clients</button><button data-t="acc" onclick="stab('acc')">Users</button>
<button data-t="dav" onclick="stab('dav')">Network drive</button><button data-t="dev" onclick="stab('dev');devices()">Devices</button><button data-t="lcd" onclick="stab('lcd')">Screen</button><button data-t="snd" onclick="stab('snd');loadAud();loadCmp()">Sound</button><button data-t="adv" onclick="stab('adv');loadAud();loadCmp()">Advanced settings</button></div>

<div data-p="net"><div class="sub" id="stast"></div>
<label class="opt"><input type="radio" name="nm" value="0" onchange="nmv()"><div><b>Hotspot</b><small>The board creates its own Wi-Fi. Default.</small></div></label>
<label class="opt"><input type="radio" name="nm" value="1" onchange="nmv()"><div><b>Home network</b><small>The board joins your Wi-Fi. If it can't find it, it turns its hotspot back on.</small></div></label>
<div id="nmsta"><div class="field">Home Wi-Fi<div style="display:flex;gap:6px"><select id="ssids"><option value="">Choose a network</option></select><button class="btn" onclick="scan()">Scan</button></div></div>
<label class="field">Wi-Fi password<input id="wpw" type="password" autocomplete="off"></label></div>
<h3>Board hotspot</h3><div class="two"><label class="field">Name<input id="apn" maxlength="31"></label>
<label class="field">New password<input id="appw" type="password" placeholder="unchanged" autocomplete="new-password"></label></div>
<h3>Address</h3><div class="sub">The name you open the board with, on its hotspot and on your home Wi-Fi: letters, digits and -.</div>
<label class="field">Name<div style="display:flex;align-items:center;gap:6px"><span class="mut">http://</span><input id="hn" maxlength="31" placeholder="quasipc"><span class="mut">.local</span></div></label>
<div class="btns"><button class="btn pri" onclick="saveNet()">Save and reboot</button></div></div>

<div data-p="acc"><h3>Master</h3><div class="sub">Sees and edits everything and manages the settings. Until it exists, anyone connected has full access.</div>
<div class="two"><input id="mn" placeholder="Name" autocapitalize="none"><input id="mpw" type="password" placeholder="Password (6+)" autocomplete="new-password"></div>
<div class="btns"><button class="btn pri" onclick="setMaster()">Save master</button></div>
<h3>People not logged in</h3><select id="gp" onchange="post('/api/guest?v='+this.value)">
<option value="1">Can view files</option><option value="0">See nothing</option><option value="2">Can view and edit files</option></select>
<div class="btns"><button class="btn" id="gapps" onclick="appsOf('*')">&#129513; Apps: …</button></div>
<h3>Users</h3><div id="users"></div>
<div class="two" style="margin-top:10px"><input id="un" placeholder="Name" autocapitalize="none"><input id="upw" type="password" placeholder="Password (4+)" autocomplete="new-password"></div>
<div class="btns"><select id="up2" style="flex:1"><option value="1">Can view</option><option value="2">Can view and edit</option><option value="0">No access</option></select>
<button class="btn pri" onclick="userOp('add',$('un').value,$('up2').value,$('upw').value)">Add user</button></div>
<p class="help">To limit someone to some folders: open the folder, press + and choose Permissions.
&#129513; chooses the apps each one may use while they run on the QuasiPC (the master: all). Inside an app, the files follow the same folder rules.</p></div>

<div data-p="cli"><div class="sub" id="clisub"></div><div id="clilist"></div>
<div class="btns"><button class="btn" onclick="clients()">Refresh</button><button class="btn pri" onclick="clients(1)">Find names</button></div>
<p class="help">Names come from the devices themselves: computers, Apple devices and many TVs answer, Android phones often don't.
To find your phone: Wi-Fi settings &rarr; this network &rarr; its Wi-Fi (MAC) address. Phones use a made-up "private" address for each network,
so it won't match the one printed on the box.</p></div>

<div data-p="dav"><p class="help" id="davinfo"></p>
<h3>While an app is open</h3><select id="bgf" onchange="post('/api/bgfiles?v='+this.value)"><option value="1">Keep the network drive on</option><option value="0">Turn the network drive off</option></select>
<p class="help" id="bgfh"></p>
<h3>Folders as ZIP</h3><select id="dzip" onchange="post('/api/davzip?v='+this.value)"><option value="1">Show "folder.zip" in each folder</option><option value="0">Don't show them</option></select>
<p class="help">Copying "Holidays.zip" from inside the Holidays folder downloads the whole folder as one ZIP, made by the board while it is copied (folders up to 3000 files). Turn it off if an app keeps the drive in sync with a computer or phone: it would copy those ZIPs too.</p></div>

<div data-p="dev"><div class="sub">Other ESP32 boards can save their logs and files here, each in its own folder:
<code>logs</code> and <code>files</code> (hidden among the system folders: open them with the &#128193; button).</div>
<div id="pinbox"></div>
<div class="prow"><span>The next board can</span><select id="pperm"><option value="1">Send (logs, files, state)</option><option value="2">Read (the Shared folder)</option><option value="3">Send and read</option></select></div>
<div class="btns"><button class="btn pri" id="pinbtn" onclick="newPin()">Pair a device</button></div>
<p class="help">Every board can read back its own folder. <b>Read</b> also opens the <b>Shared</b> folder of the NAS: put there what the boards should see; boards with <b>Send</b> can publish in <code>Shared/&lt;their name&gt;</code>.</p>
<h3>Paired devices</h3><div id="devlist"></div>
<p class="help"><b>DogC</b>: open its page, section <i>NAS Backup</i>, turn it on and type the PIN. It connects wirelessly (ESP-NOW),
even when the NAS uses its own hotspot: the hotspot then moves to DogC's Wi-Fi channel<span id="devch"></span>.</p>
<p class="help">Other boards: use the NasLogger library (folder <code>extras/NasLogger</code> of the project):
<code>nas.pair("name", "PIN")</code> once, then <code>nas.log("...")</code>. Logs are buffered on the device and sent every 30 seconds,
also while an app is open on the board (not the Wi-Fi Extender: then they wait and are sent later).</p></div>

<div data-p="lcd"><h3>Screen</h3><select id="scrm" onchange="scrMode(this.value)">
<option value="0">Detect at startup</option><option value="1">Always on</option><option value="2">No screen</option></select>
<p class="help" id="scrst"></p><div id="lcdopts"><h3>Panel</h3><select id="preset" onchange="preset(this.value)"><option value="">Choose a preset...</option>
<option value="0,80,160,26,1,26,1,3,1,1">0.96&quot; 80x160 ST7735 (IPS)</option><option value="0,80,160,24,0,24,0,3,1,1">0.96&quot; 80x160 ST7735 (offset 24)</option>
<option value="0,128,160,0,0,0,0,1,0,0">1.8&quot; 128x160 ST7735</option><option value="0,128,128,2,1,2,3,1,0,1">1.44&quot; 128x128 ST7735</option>
<option value="1,135,240,52,40,53,40,1,1,0">1.14&quot; 135x240 ST7789</option><option value="1,172,320,34,0,34,0,1,1,0">1.47&quot; 172x320 ST7789</option>
<option value="1,240,280,0,20,0,20,1,1,0">1.69&quot; 240x280 ST7789</option><option value="1,240,240,0,0,0,80,1,1,0">1.3&quot; 240x240 ST7789</option>
<option value="2,122,250,0,0,0,0,1,0,0">2.13&quot; e-ink 122x250 (SSD1680)</option><option value="2,128,296,0,0,0,0,1,0,0">2.9&quot; e-ink 128x296 (SSD1680)</option></select>
<div class="two"><label class="field">Driver<select id="drv" onchange="einkOpts()"><option value="0">ST7735</option><option value="1">ST7789</option><option value="2">E-ink</option></select></label>
<label class="field">Rotation<select id="rot"><option>0</option><option>1</option><option>2</option><option>3</option></select></label>
<label class="field">Width<input id="w" type="number"></label><label class="field">Height<input id="h" type="number"></label>
<label class="field">Column offset<input id="c1" type="number"></label><label class="field">Row offset<input id="r1" type="number"></label>
<label class="field">Column offset 2<input id="c2" type="number"></label><label class="field">Row offset 2<input id="r2" type="number"></label>
<label class="field">Invert colours<select id="ips"><option value="1">Yes</option><option value="0">No</option></select></label>
<label class="field">Red/blue swapped<select id="bgr"><option value="1">Yes</option><option value="0">No</option></select></label></div>
<div id="einkopts" class="hide"><div class="two"><label class="field">BUSY pin<select id="ebsy"><option value="-1">Not connected</option></select></label>
<div class="field">Inks besides black and white<label><input type="checkbox" id="eikr"> Red</label><label><input type="checkbox" id="eiky"> Yellow</label></div></div>
<p class="help">E-ink: CS, DC and RST on the screen's pins, BUSY on a free pin. Black and white, or with red or yellow: SSD1680 panels; red and yellow together: JD79660 (4-colour panels, e.g. WeAct 1.54&quot;). The paper shows a QuasiOS logo and stays still; apps show only their name, unless made for e-ink (their page on the phone is the screen then). Offsets, inversion and red/blue don't apply. Applying restarts the board.</p></div>
<div class="btns"><button class="btn pri" onclick="applyLcd()">Apply</button><button class="btn" onclick="post('/api/test')">Show test</button></div>
<p class="help">Correct test: frame on every edge, RED square top left, GREEN bottom right. Red shows as blue: change "Red/blue swapped". Negative colours: change "Invert colours".</p>
<div id="blsec"><h3>Backlight pin</h3><div class="two"><select id="blp"><option value="-1">None (software)</option></select>
<select id="bla"><option value="0">Active high</option><option value="1">Active low</option></select></div>
<div class="btns"><button class="btn" onclick="scr('blp='+$('blp').value+'&bla='+$('bla').value)">Use this pin</button></div>
<p class="help">The pin that switches the screen's light: it depends on the board, the screen and the wiring. QuasiPC's 0.96&quot; screen: GPIO3, active high.
Another board or screen: try the free pins one by one (<b>Use this pin</b>, then <b>Turn off</b> at the top): the right one turns the light off for real.
If none does, the light is wired to the power and can't be switched off.</p></div></div></div>

<div data-p="snd"><h3>Sound</h3><label class="field">The sound comes out of<select id="auo" onchange="saveOut()"></select></label><p class="help" id="auon"></p>
<div id="cmpbox" class="hide"><h3>Bluetooth speaker</h3><p class="help" id="cmpst"></p>
<div class="btns"><button class="btn pri" id="cmpscan" onclick="cmpDo('scan')">Search for speakers</button><button class="btn hide" id="cmpdis" onclick="cmpDo('disconnect')">Disconnect</button><button class="btn hide" id="cmpfor" onclick="cmpDo('forget')">Forget the speaker</button></div><div id="cmplist"></div></div>
</div>

<div data-p="adv"><div id="cmpadv" class="hide"><h3>QuasiOS Companion</h3><p class="help" id="cmpdev"></p></div>
<h3>Board audio</h3><p class="help">None on a board with no audio: QuasiOS works the same. A <b>speaker</b> (an I2S amplifier, e.g. MAX98357A) is an output of Music;
a <b>microphone</b> (I2S, e.g. INMP441, on the speaker's BCLK and WS, or alone on its own two) is only for the apps that ask for it, e.g. Vocalino. &quot;-&quot;: not connected.</p>
<div class="two"><label class="field">BCLK / SCK<select id="aub"></select></label><label class="field">LRC / WS<select id="auw"></select></label>
<label class="field">Speaker: DIN<select id="aud"></select></label><label class="field">Microphone: SD<select id="aui"></select></label></div>
<div class="btns"><button class="btn pri" onclick="saveAud()">Save</button><button class="btn hide" id="ausug" onclick="sugAud()">The suggested pins</button></div><p class="help" id="aust"></p>
<h3>System</h3><div class="help" id="sysinfo">...</div>
<p class="help">Developers: <a href="#" onclick="guide();return false" style="color:var(--acc)">how to make an app for QuasiOS</a> (from the microSD, <code>/docs/app-development.txt</code>, or from GitHub). <a href="#" onclick="guideSave();return false" style="color:var(--acc)">Save the latest on the microSD</a>.</p>
<p class="help" id="crtl"></p>
<h3>Board</h3><div class="btns"><button class="btn dan" onclick="if(confirm('Reboot the board?'))post('/api/reboot')">Reboot</button></div></div>
<button class="btn bclose" onclick="closeSheet()">&#10005; Close</button>
</div>

<script src="/os/tap.js"></script>
<script>
let CR=[],IT=null,S=0,D='/',W=0,CB=null,ME={base:0},FILES=[],VP=null,SCR={};
const $=id=>document.getElementById(id),enc=encodeURIComponent;
const fmt=b=>b<1024?b+' B':b<1048576?(b/1024).toFixed(1)+' KB':b<1073741824?(b/1048576).toFixed(1)+' MB':(b/1073741824).toFixed(2)+' GB';
const esc=s=>String(s).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
const LV=['No access','Can view','Can view and edit','Master'];
let tT;
function toast(t,err,keep){const e=$('toast');clearTimeout(tT);if(!t){e.classList.add('hide');return}e.className='toast'+(err?' err':'');e.textContent=t;if(!keep)tT=setTimeout(()=>e.classList.add('hide'),err?5000:2600)}
async function post(u){const r=await fetch(u,{method:'POST'});const t=await r.text();if(t)toast(t,!r.ok);if(r.status==401)openLogin();return r.ok}

// ---------- sheets ----------
let sheetTpl=null,askRes=null;
function openSheet(html){closeSheet();$('sheet').innerHTML='<div class="grab"></div>'+html;$('back').classList.remove('hide')}
function openTpl(id){closeSheet();const t=$(id),s=$('sheet');s.innerHTML='<div class="grab"></div>';while(t.firstChild)s.appendChild(t.firstChild);sheetTpl=t;$('back').classList.remove('hide')}
function closeSheet(){const s=$('sheet');if(sheetTpl){[...s.childNodes].slice(1).forEach(n=>sheetTpl.appendChild(n));sheetTpl=null}
 s.innerHTML='';$('back').classList.add('hide');if(askRes){const r=askRes;askRes=null;r(null)}}
// small dialog: a text field (val!=null) or a confirmation. Resolves with the text ('' for a confirmation), null if cancelled.
function ask(title,sub,okLabel,danger,val){return new Promise(res=>{
 openSheet(`<h2>${esc(title)}</h2>${sub?`<div class="sub">${esc(sub)}</div>`:''}<form id="askf">${val!=null?`<input id="askv" value="${esc(val)}" autocapitalize="none">`:''}
 <div class="btns"><button type="button" class="btn" onclick="closeSheet()">Cancel</button><button class="btn ${danger?'dan':'pri'}">${esc(okLabel)}</button></div></form>`);
 askRes=res;$('askf').onsubmit=e=>{e.preventDefault();const v=val!=null?$('askv').value.trim():'';askRes=null;closeSheet();res(v)};
 if(val!=null){const i=$('askv');i.focus();const d=val.lastIndexOf('.');i.setSelectionRange(0,d>0?d:val.length)}})}

// ---------- file list ----------
const ext=n=>n.includes('.')?n.split('.').pop().toLowerCase():'';
const VID=['mp4','m4v','mov','webm','mkv','3gp','avi'],AUD=['mp3','m4a','wav','ogg','flac'],IMG=['jpg','jpeg','png','gif','bmp','webp','svg'];
const TXT=['txt','md','csv','log','json','ini','cfg','conf','xml','html','htm','css','js','c','cpp','h','hpp','py','sh','yaml','yml','srt','toml','ino','nfo',''];
function icon(f){if(f.d)return'&#128193;';const e=ext(f.n);return IMG.includes(e)?'&#128444;':VID.includes(e)||e=='mjpeg'?'&#127916;':AUD.includes(e)?'&#127925;':e=='pdf'?'&#128213;':TXT.includes(e)?'&#128196;':'&#128462;'}
const pathOf=n=>(D=='/'?'':D)+'/'+n;
const storeLabel=s=>s?'Internal':(ME.sdname||'microSD');
function setStore(s){selMode(0);S=s;D='/';load()}
function cd(p){selMode(0);D=p;load()}
// home (blocks) or the file explorer; the phone's back button goes home
function view(){const f=location.hash=='#files';$('vhome').classList.toggle('hide',f);$('vfiles').classList.toggle('hide',!f);$('foot').classList.toggle('hide',f);vis();scrollTo(0,0)}
let pushed=0;
function goFiles(){if(location.hash!='#files'){pushed=1;location.hash='files'}else view()}
function goHome(){if(pushed){pushed=0;history.back()}else{history.replaceState(null,'',location.pathname);view()}}
addEventListener('hashchange',()=>{if(location.hash!='#files')pushed=0;view()});
async function load(){
 $('t0').classList.toggle('on',S==0);$('t1').classList.toggle('on',S==1);
 let c=`<a onclick="cd('/')" title="${esc(storeLabel(S))}">&#8962;</a>`,acc='';CR=[];
 D.split('/').filter(x=>x).forEach(p=>{acc+='/'+p;CR.push(acc);c+=`<span>&#8250;</span><a onclick="cd(CR[${CR.length-1}])">${esc(p)}</a>`});
 $('crumb').innerHTML=c;$('crumb').classList.toggle('hide',D=='/');FILES=[];ALLF=[];
 if(LD!==S+'|'+D){LD=S+'|'+D;$('q').value=''}
 const up=D.replace(/\/[^/]+$/,'');$('upb').classList.toggle('hide',D=='/');$('upb').innerHTML='<b>&#8592;</b> Back to '+esc(up?up.split('/').pop():storeLabel(S));
 const r=await fetch(`/api/list?s=${S}&d=${enc(D)}`);
 if(r.status==401||r.status==403){W=0;vis();$('usage').innerHTML='';
  $('list').innerHTML=`<div class="empty">${r.status==401?'Log in to see these files.<br><br><button class="btn pri" onclick="openLogin()">Log in</button>':'You don\'t have access to this folder.'}</div>`;return}
 const j=await r.json();W=j.w;vis();
 $('usage').innerHTML=j.ok&&j.total?`${fmt(j.used)} of ${fmt(j.total)} used<div class="meter"><i style="width:${Math.max(1,Math.round(j.used*100/j.total))}%"></i></div>`:'';
 if(D=='/')$('hfs').textContent=j.ok&&j.total?`${storeLabel(S)}: ${fmt(j.total-j.used)} free`:'microSD and internal memory';
 if(!j.ok){$('list').innerHTML=`<div class="empty">${S?'Internal memory not available.':'No microSD card found.'}</div>`;return}
 ALLF=j.files;render()}
// ---------- order and search (this folder) ----------
let ALLF=[],LD='',SORT=localStorage.getItem('nassort')||'name';
const fold=t=>t.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
function setSort(v){SORT=v;localStorage.setItem('nassort',v);render()}
function sorter(a,b){const nm=a.n.localeCompare(b.n,undefined,{numeric:true,sensitivity:'base'}),k=SORT.replace('-',''),dn=SORT[0]=='-'?-1:1;
 if(a.d!=b.d)return b.d-a.d;   // folders first
 if(k=='name')return dn*nm;
 if(k=='type')return ext(a.n).localeCompare(ext(b.n))||nm;
 return dn*((a[k]||0)-(b[k]||0))||nm}
function render(){$('sort').value=SORT;
 const q=fold($('q').value.trim()),words=q.split(/\s+/).filter(x=>x);
 FILES=ALLF.filter(f=>{const n=fold(f.n);return words.every(w=>n.includes(w))}).sort(sorter);
 $('found').classList.toggle('hide',!words.length);$('found').textContent=words.length?`${FILES.length} of ${ALLF.length} match`:'';
 let h='';
 FILES.forEach((f,i)=>{h+=`<div class="row${SEL.has(f.n)?' sel':''}" data-i="${i}" onclick="tap(${i})"><span class="ck"></span><span class="ic${!f.d&&IMG.includes(ext(f.n))?' th':''}">${icon(f)}</span><span class="nm">${esc(f.n)}</span><span class="sz">${f.d?'':fmt(f.s)}</span>`+
  `<span class="more" onclick="event.stopPropagation();itemSheet(${i})">&#8942;</span></div>`});
 if(!FILES.length)h+=ALLF.length?'<div class="empty">Nothing here matches.</div>':`<div class="empty">This folder is empty.${W?'<br>Press + to upload files.':''}</div>`;
 $('list').innerHTML=h;SEL.forEach(n=>ALLF.some(f=>f.n==n)||SEL.delete(n));selBar();thumbsStart()}
function vis(){$('fab').classList.toggle('hide',(!W&&!ME.admin)||location.hash!='#files'||SELM);clipBar()}
// a folder opens; a picture opens in the viewer; another file shows what you can do with it
// (while choosing several: it's chosen)
function tap(i){if(SELM)return selToggle(i);const f=FILES[i];if(f.d)cd(pathOf(f.n));else if(IMG.includes(ext(f.n)))phone(pathOf(f.n));else itemSheet(i)}

// ---------- grid view and thumbnails ----------
// Thumbnails cost the board little: a camera JPEG carries a small preview in its EXIF (in the
// first 64 KB, asked with Range); other pictures up to 1.5 MB are shrunk here. They stay in this
// browser (IndexedDB), so a folder seen once shows them at once.
let GRID=localStorage.getItem('nasgrid')=='1';
function setGrid(g){GRID=g;localStorage.setItem('nasgrid',g?'1':'0');$('list').classList.toggle('grid',g);$('gridb').innerHTML=g?'&#9776; List':'&#9638; Grid'}
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const THU=new Map();let thGen=0,thQ=[],thRun=0,thIO=null,IDB=null;
function idb(){return IDB||(IDB=new Promise(r=>{try{const q=indexedDB.open('qnas',1);q.onupgradeneeded=()=>q.result.createObjectStore('th');q.onsuccess=()=>r(q.result);q.onerror=()=>r(null)}catch(e){r(null)}}))}
async function thGet(k){const d=await idb();if(!d)return;return new Promise(r=>{try{const q=d.transaction('th').objectStore('th').get(k);q.onsuccess=()=>r(q.result);q.onerror=()=>r()}catch(e){r()}})}
async function thPut(k,v){const d=await idb();v.a=Date.now();if(d)try{d.transaction('th','readwrite').objectStore('th').put(v,k)}catch(e){}}
async function thPrune(){const d=await idb();if(!d)return;   // at most 4000 thumbnails here: the oldest go, down to 3000
 try{const st=d.transaction('th').objectStore('th'),q=st.count();q.onsuccess=()=>{if(q.result<=4000)return;const ks=[],c=st.openCursor();
  c.onsuccess=()=>{const cu=c.result;if(cu){ks.push([cu.key,cu.value&&cu.value.a||0]);cu.continue();return}
   ks.sort((a,b)=>a[1]-b[1]);const w=d.transaction('th','readwrite').objectStore('th');ks.slice(0,ks.length-3000).forEach(k=>w.delete(k[0]))}}}catch(e){}}
setTimeout(thPrune,8000);
const thKey=(s,p,f)=>s+'|'+p+'|'+f.s+'|'+(f.t||0);
function thumbsStart(){thGen++;thQ=[];if(thIO)thIO.disconnect();if(!window.IntersectionObserver)return;
 const g=thGen,s=S,d=D;
 thIO=new IntersectionObserver(es=>{for(const e of es)if(e.isIntersecting){thIO.unobserve(e.target);thQ.push([g,+e.target.parentNode.dataset.i,e.target,s,d])}thPump()},{rootMargin:'400px'});
 document.querySelectorAll('#list .ic.th').forEach(x=>thIO.observe(x))}
async function thPump(){if(thRun)return;thRun=1;
 while(thQ.length){if(VP){await sleep(600);continue}   // the open picture comes first
  const [g,i,el,s,d]=thQ.shift();const f=FILES[i];if(g!=thGen||!f)continue;
  try{const t=await thumb(s,(d=='/'?'':d)+'/'+f.n,f);if(t&&g==thGen)thShow(el,t)}catch(e){}}
 thRun=0}
function thShow(el,t){el.innerHTML=`<img src="${t.u}" alt=""${t.r?` style="transform:rotate(${t.r}deg)"`:''}>`}
async function thumb(s,p,f){const k=thKey(s,p,f);if(THU.has(k))return THU.get(k);
 let v=await thGet(k);if(!v){v=await thMake(s,p,f);thPut(k,v)}
 const t=v.b?{u:URL.createObjectURL(v.b),r:v.r||0}:null;THU.set(k,t);return t}
async function thFetch(u,o){for(let k=0;k<4;k++){const r=await fetch(u,o);if(r.status==503){await sleep(2000);continue}if(!r.ok)throw 0;return r}throw 0}
async function thMake(s,p,f){const e=ext(f.n),u=`/raw?s=${s}&p=${enc(p)}`+(VER[p]?'&v='+VER[p]:'');
 if(e=='jpg'||e=='jpeg'){const b=new Uint8Array(await(await thFetch(u,{headers:{Range:'bytes=0-65535'}})).arrayBuffer());
  const t=exifThumb(b);if(t)return{b:new Blob([t.d],{type:'image/jpeg'}),r:t.r};
  if(b.length>=f.s)return{b:await shrink(new Blob([b]))}}
 if(f.s>1572864)return{b:null};
 return{b:await shrink(await(await thFetch(u)).blob())}}
function shrink(blob){return new Promise(res=>{const u=URL.createObjectURL(blob),im=new Image();
 im.onload=()=>{URL.revokeObjectURL(u);thCanvas(im).then(res)};im.onerror=()=>{URL.revokeObjectURL(u);res(null)};im.src=u})}
function thCanvas(im){const w=im.naturalWidth,h=im.naturalHeight;if(!w||!h)return Promise.resolve(null);
 const k=Math.min(1,240/Math.max(w,h)),c=document.createElement('canvas');c.width=Math.max(1,Math.round(w*k));c.height=Math.max(1,Math.round(h*k));
 const x=c.getContext('2d');x.fillStyle='#1a1a1a';x.fillRect(0,0,c.width,c.height);x.drawImage(im,0,0,c.width,c.height);
 return new Promise(r=>{try{c.toBlob(b=>r(b),'image/jpeg',.8)}catch(e){r(null)}})}
function exifThumb(b){let i=2;   // the preview inside a JPEG's EXIF (IFD1), and how to turn it
 while(i+10<b.length&&b[i]==0xFF){const m=b[i+1],L=b[i+2]<<8|b[i+3];
  if(m==0xE1&&b[i+4]==0x45&&b[i+5]==0x78&&b[i+6]==0x69&&b[i+7]==0x66){
   const T=i+10,le=b[T]==0x49,lim=Math.min(b.length-T,L-8),
    g16=o=>le?b[T+o]|b[T+o+1]<<8:b[T+o]<<8|b[T+o+1],
    g32=o=>(le?b[T+o]|b[T+o+1]<<8|b[T+o+2]<<16|b[T+o+3]<<24:b[T+o]<<24|b[T+o+1]<<16|b[T+o+2]<<8|b[T+o+3])>>>0;
   const o0=g32(4);if(o0+2>lim)return null;const n=g16(o0);if(o0+6+n*12>lim)return null;
   let r=1;for(let k=0;k<n;k++){const e=o0+2+k*12;if(g16(e)==0x0112)r=g16(e+8)}
   const o1=g32(o0+2+n*12);if(!o1||o1+2>lim)return null;const n1=g16(o1);let off=0,len=0;
   for(let k=0;k<n1&&o1+14+k*12<=lim;k++){const e=o1+2+k*12,t=g16(e);if(t==0x0201)off=g32(e+8);if(t==0x0202)len=g32(e+8)}
   if(!off||!len||off+len>lim||b[T+off]!=0xFF||b[T+off+1]!=0xD8)return null;
   return{d:b.slice(T+off,T+off+len),r:{3:180,6:90,8:270}[r]||0}}
  if(m==0xDA)break;i+=2+L}
 return null}
function thFromImg(p,im){const f=FILES.find(x=>!x.d&&pathOf(x.n)==p);if(!f)return;const k=thKey(S,p,f);if(THU.get(k))return;   // the picture just opened: its thumbnail for free
 thCanvas(im).then(b=>{if(!b)return;thPut(k,{b});const t={u:URL.createObjectURL(b),r:0};THU.set(k,t);
  const el=document.querySelector(`#list .row[data-i="${FILES.indexOf(f)}"] .ic.th`);if(el)thShow(el,t)})}

// ---------- choosing several (Select, or a long press) ----------
let SELM=false;const SEL=new Set();
const selF=()=>FILES.filter(f=>SEL.has(f.n));
function selMode(on){SELM=!!on;if(!SELM){SEL.clear();document.querySelectorAll('#list .row.sel').forEach(r=>r.classList.remove('sel'))}
 $('list').classList.toggle('selm',SELM);$('selb').classList.toggle('on',SELM);selBar()}
function selRow(i){const r=document.querySelector(`#list .row[data-i="${i}"]`);if(r)r.classList.toggle('sel',SEL.has(FILES[i].n))}
function selToggle(i){const n=FILES[i].n;SEL.has(n)?SEL.delete(n):SEL.add(n);selRow(i);selBar()}
function selAll(){const all=SEL.size<FILES.length;FILES.forEach((f,i)=>{all?SEL.add(f.n):SEL.delete(f.n);selRow(i)});selBar()}
function selBar(){$('selbar').classList.toggle('hide',!SELM);
 if(SELM){$('seltxt').textContent=SEL.size?SEL.size+' selected':'Tap the files to choose';$('selact').disabled=!SEL.size;$('selall').textContent=SEL.size&&SEL.size==FILES.length?'None':'All'}
 vis()}
function selSheet(){const fs=selF();if(!fs.length)return;const ed=fs.every(f=>f.p>=2),nf=fs.filter(f=>!f.d).length,nd=fs.length-nf;
 const a=(ic,label,fn,cls)=>`<button class="act ${cls||''}" onclick="closeSheet();${fn}"><span class="ic">${ic}</span>${label}</button>`;
 let h=`<h2>${fs.length} selected</h2><div class="sub">${[nf?nf+' file'+(nf>1?'s':''):'',nd?nd+' folder'+(nd>1?'s':''):''].filter(x=>x).join(', ')}${ed?'':' &middot; some you can only view'}</div>`;
 h+=a('&#10697;','Copy','selClip(1)');
 if(ed)h+=a('&#10140;','Move','selClip(0)');
 h+=a('&#128230;','Download as ZIP','zipDl(D,selF().map(f=>f.n));selMode(0)');
 if(nf&&!nd&&nf<=5)h+=a('&#11015;','Download'+(nf>1?' the '+nf+' files':''),'selDl()');
 if(ed)h+=a('&#128465;','Delete','selDel()','dan')+(S==0?a('&#128293;','Shred','selShred()','dan'):'');
 openSheet(h)}
function selClip(copy){CB={s:S,ps:selF().map(f=>pathOf(f.n)),copy};selMode(0);clipBar();toast('Open the folder where they should go, then press Paste here')}
async function selDl(){const fs=selF().filter(f=>!f.d);for(const f of fs){const a=document.createElement('a');a.href=`/dl?s=${S}&p=${enc(pathOf(f.n))}`;a.download=f.n;
 document.body.appendChild(a);a.click();a.remove();await sleep(900)}}
async function selDel(){const fs=selF(),nd=fs.filter(f=>f.d).length;
 if(await ask(`Move ${fs.length} item${fs.length>1?'s':''} to the Trash?`,(nd?'The folders with everything in them. ':'')+'You can restore them from the Trash for 30 days.','Move to Trash',1)===null)return;
 let bad=0,why='';
 for(let k=0;k<fs.length;k++){toast(`Moving to the Trash ${k+1} of ${fs.length}...`,0,1);
  const r=await fetch(`/api/del?s=${S}&p=${enc(pathOf(fs[k].n))}`,{method:'POST'}).catch(()=>null);if(!r||!r.ok){bad++;why=r?await r.text():'Board not reachable'}}
 toast(bad?`${fs.length-bad} in the Trash, ${bad} not: ${why}`:`${fs.length} moved to the Trash`,!!bad);selMode(0);load()}
// a long press on a file starts choosing
let lpT=0,lpDone=0;
document.addEventListener('pointerdown',e=>{const r=e.target.closest&&e.target.closest('#list .row[data-i]');if(!r||SELM||e.button>0)return;lpDone=0;clearTimeout(lpT);
 lpT=setTimeout(()=>{lpDone=1;selMode(1);selToggle(+r.dataset.i);if(navigator.vibrate)navigator.vibrate(25)},520)});
['pointerup','pointercancel','scroll'].forEach(ev=>document.addEventListener(ev,()=>clearTimeout(lpT),true));
document.addEventListener('click',e=>{if(lpDone&&e.target.closest&&e.target.closest('#list')){e.stopPropagation();e.preventDefault()}lpDone=0},true);
document.addEventListener('contextmenu',e=>{if(e.target.closest&&e.target.closest('#list .row'))e.preventDefault()});

function itemSheet(i){
 const f=FILES[i],p=pathOf(f.n),P='IT';IT=p;
 const a=(ic,label,fn,cls)=>`<button class="act ${cls||''}" onclick="closeSheet();${fn}"><span class="ic">${ic}</span>${label}</button>`;
 let h=`<h2><span>${icon(f)}</span>${esc(f.n)}</h2><div class="sub">${f.d?'Folder':fmt(f.s)}</div>`;
 if(f.d)h+=a('&#128194;','Open',`cd(${P})`)+a('&#128230;','Download as ZIP',"zipDl(D,[IT.split('/').pop()])");
 else h+=a('&#128065;','Open on this device',`phone(${P})`)+(ME.lcd?a('&#128421;','Show on the board screen',`show(${P})`):'')+
  a('&#11015;','Download',`location.href='/dl?s=${S}&p='+enc(IT)`);
 h+=a('&#10697;','Copy',`clip(${P},1)`);
 if(ME.base>=2||ME.admin)h+=a('&#128279;','Share link (QR)',`shareLink(${P},${f.d?1:0})`);
 if(!f.d&&IMG.includes(ext(f.n)))h+=a('&#9432;','Info',`photoInfo(${P})`);
 if(f.p>=2&&ROTX.includes(ext(f.n)))h+=a('&#10227;','Turn right',`rotate(${P},1)`)+a('&#10226;','Turn left',`rotate(${P},-1)`);
 if(f.p>=2)h+=a('&#10140;','Move',`clip(${P},0)`)+a('&#9998;','Rename',`ren(${P})`)+a('&#128465;','Delete',`del(${P},${f.d})`,'dan')+(S==0?a('&#128293;','Shred',`shred([${P}],${f.d})`,'dan'):'');
 openSheet(h)}

// a link for guests to a file or folder: read only, no account, it expires; its QR on the board's screen
async function shareLink(p,dir){
 openSheet(`<h2>&#128279; Share ${dir?'this folder':'this file'}</h2><div class="sub">${esc(p)}</div>
 <p class="note">Whoever has the link can ${dir?'see and download what is inside':'open and download it'}, without an account, read only. Its QR code appears on the board's screen.</p>
 <div class="prow"><span>The link works for</span><select id="shh"><option value="1">1 hour</option><option value="24" selected>1 day</option><option value="168">7 days</option></select></div>
 <div class="btns"><button class="btn" onclick="closeSheet()">Cancel</button><button class="btn pri" style="flex:2" id="shgo">Make the link</button></div>`);
 $('shgo').onclick=async()=>{const r=await fetch(`/api/share?s=${S}&p=${enc(p)}&h=${$('shh').value}`,{method:'POST'});if(!r.ok){toast(await r.text(),1);if(r.status==401)openLogin();return}
  const j=await r.json();
  openSheet(`<h2>&#128279; Link ready</h2><div class="sub">until ${esc(j.until)}${j.lcd?' &middot; its QR is on the board\'s screen':''}</div>
  <img src="/api/share/qr.svg?t=${j.t}" alt="QR code" style="display:block;width:min(70vw,260px);margin:10px auto;background:#fff;border-radius:8px;image-rendering:pixelated">
  <p style="word-break:break-all;text-align:center;font-family:ui-monospace,monospace;font-size:.9em">${esc(j.url)}</p>
  <div class="btns"><button class="btn" onclick="closeSheet()">Done</button><button class="btn pri" style="flex:2" onclick="copyUrl('${esc(j.url)}')">Copy the link</button></div>
  <p class="note">The links you made: Apps &rarr; Share (there you can stop them).</p>`)}}
async function copyUrl(u){try{await navigator.clipboard.writeText(u);toast('Copied')}catch(e){toast('Select the link and copy it by hand',1)}}
function folderSheet(){
 const a=(ic,label,fn)=>`<button class="act" onclick="closeSheet();${fn}"><span class="ic">${ic}</span>${label}</button>`;
 let h=`<h2>${esc(D=='/'?storeLabel(S):D.split('/').pop())}</h2><div class="sub">This folder</div>`;
 if(W)h+=a('&#8679;','Upload files',"$('up').click()")+a('&#128193;','New folder','mkdir()');
 if(W&&CB)h+=a('&#128203;','Paste '+esc(cbName()),'paste()');
 if(FILES.filter(x=>!x.d&&IMG.includes(ext(x.n))).length>1)h+=a('&#9654;','Slideshow of the pictures here','slideFrom()');
 if(FILES.length)h+=a('&#128230;','Download this folder as ZIP','zipHere()');
 h+=a('&#128465;','Trash','trashSheet()');
 if(ME.admin)h+=a('&#128274;','Permissions','acl()');
 openSheet(h)}

// ---------- actions ----------
async function show(p){toast('Sending to the board screen...',0,1);const r=await fetch(`/api/show?s=${S}&p=${enc(p)}`,{method:'POST'});toast(await r.text(),!r.ok&&r.status!=409);if(r.status==409&&VP!=p)phone(p)}
let phTimer;
async function phone(p){
 const e=ext(p),u=rawU(p),b=$('vbody'),name=p.split('/').pop();VP=p;
 $('vname').textContent=name;$('vinfo').classList.toggle('hide',!IMG.includes(e));
 if(VID.includes(e))b.innerHTML=`<video src="${u}" controls autoplay playsinline></video>`;
 else if(AUD.includes(e))b.innerHTML=`<audio src="${u}" controls autoplay></audio>`;
 else if(IMG.includes(e)){const f=FILES.find(x=>!x.d&&pathOf(x.n)==p),t=f&&THU.get(thKey(S,p,f));
  b.innerHTML=(t&&!t.r?`<img class="vph" src="${t.u}">`:'')+'<div class="vload">Loading...</div>';
  const im=new Image();im.onload=()=>{if(VP!=p)return;b.innerHTML='';b.appendChild(im);thFromImg(p,im);vPre();slideNext()};
  im.onerror=()=>{if(VP==p)b.innerHTML='<div class="empty">This picture can\'t be shown here.</div>';slideNext()};im.src=u}
 else if(e=='pdf')b.innerHTML=`<iframe src="${u}"></iframe>`;
 else if(TXT.includes(e)){b.innerHTML='<pre class="mono">...</pre>';b.firstChild.textContent=await(await fetch(u)).text()}
 else b.innerHTML=`<div class="empty">No preview for this kind of file.<br><br><a class="btn pri" href="/dl?s=${S}&p=${enc(p)}">Download</a></div>`;
 VG=IMG.includes(e)?FILES.filter(x=>!x.d&&IMG.includes(ext(x.n))).map(x=>pathOf(x.n)):[];
 const gi=VG.indexOf(p),many=gi>=0&&VG.length>1;
 $('vprev').classList.toggle('hide',!many);$('vnext').classList.toggle('hide',!many);$('vprev').disabled=gi<=0;$('vnext').disabled=gi>=VG.length-1;
 $('vcnt').textContent=many?`${gi+1} / ${VG.length}`:'';$('vplay').classList.toggle('hide',!many);
 if(SL.on&&!many)slideStop();
 $('viewer').classList.remove('hide');
 const kind=VID.includes(e)?'video':AUD.includes(e)?'audio':IMG.includes(e)?'photo':e=='pdf'?'pdf':TXT.includes(e)?'text':'file';
 const m=b.querySelector('video,audio');
 const rep=()=>fetch(`/api/phone?n=${enc(name)}&k=${kind}`+(m?`&t=${m.currentTime||0}&d=${m.duration||0}&pl=${m.paused?0:1}`:''),{method:'POST'});
 clearInterval(phTimer);rep();phTimer=setInterval(rep,2000);
 if(m){m.onplay=rep;m.onpause=rep;m.onseeked=rep}}
let VG=[],VPRE=null,swX=0,swY=0;
function vstep(d){let i=VG.indexOf(VP)+d;if(SL.on)i=(i+VG.length)%VG.length;if(VP&&i>=0&&i<VG.length)phone(VG[i])}
function vPre(){let i=VG.indexOf(VP)+1;if(SL.on)i%=VG.length;if(i>0&&i<VG.length||SL.on&&VG.length>1){VPRE=new Image();VPRE.src=rawU(VG[i])}}   // the next one, ready
// the viewer's other actions
function vMenu(){const p=VP,e=ext(p),f=FILES.find(x=>!x.d&&pathOf(x.n)==p),img=IMG.includes(e);IT=p;
 const a=(ic,label,fn)=>`<button class="act" onclick="closeSheet();${fn}"><span class="ic">${ic}</span>${label}</button>`;
 let h=`<h2>${esc(p.split('/').pop())}</h2><div class="sub">${f?fmt(f.s):''}</div>`;
 if(img&&VG.length>1)h+=a('&#9654;',SL.on?'Stop the slideshow':'Slideshow','slideToggle()');
 if(img)h+=a('&#9432;','Info','photoInfo(IT)');
 if(f&&f.p>=2&&ROTX.includes(e))h+=a('&#10227;','Turn right','rotate(IT,1)')+a('&#10226;','Turn left','rotate(IT,-1)');
 if(ME.lcd)h+=a('&#128421;','Show on the board screen','show(IT)');
 h+=a('&#11015;','Download',`location.href='/dl?s=${S}&p='+enc(IT)`);
 if(img&&VG.length>1){h+=`<h3>Slideshow</h3><div class="chips" id="slsp">${[3,5,10,20].map(v=>`<button class="${SL.sec==v?'on':''}" onclick="slideSpeed(${v})">${v} sec</button>`).join('')}</div>`;
  if(ME.lcd)h+=`<label class="prow"><span>Also on the QuasiPC's screen</span><input type="checkbox" ${SL.scr?'checked':''} onchange="SL.scr=this.checked;localStorage.setItem('nasslscr',this.checked?1:0)"></label>`}
 openSheet(h)}

// ---------- slideshow ----------
// Each picture stays SL.sec seconds once it is on screen (the board's Wi-Fi decides how fast the
// next one arrives); it goes round, full screen, the screen kept awake. A tap shows the controls.
const SL={on:0,t:0,sec:+localStorage.getItem('nassl')||5,scr:localStorage.getItem('nasslscr')=='1',lock:null,ct:0};
function slideSpeed(v){SL.sec=v;localStorage.setItem('nassl',v);document.querySelectorAll('#slsp button').forEach(b=>b.classList.toggle('on',b.textContent==v+' sec'));if(SL.on)slideNext()}
function slideToggle(){SL.on?slideStop():slideStart()}
async function slideStart(){if(VG.length<2)return;SL.on=1;const v=$('viewer');v.classList.add('slide');$('vplay').innerHTML='&#10074;&#10074;';
 try{if(v.requestFullscreen)await v.requestFullscreen()}catch(e){}
 try{if(navigator.wakeLock)SL.lock=await navigator.wakeLock.request('screen')}catch(e){}
 slideMsg(`Slideshow: ${SL.sec} sec each. Tap for the controls`);slideNext();slideScr()}
function slideStop(){if(!SL.on)return;SL.on=0;clearTimeout(SL.t);$('viewer').classList.remove('slide','ctl');$('vplay').innerHTML='&#9654;';
 try{if(document.fullscreenElement)document.exitFullscreen()}catch(e){}
 try{if(SL.lock)SL.lock.release()}catch(e){}SL.lock=null;slideMsg('Slideshow stopped')}
function slideNext(){if(!SL.on)return;clearTimeout(SL.t);SL.t=setTimeout(()=>{if(SL.on){vstep(1);slideScr()}},SL.sec*1000)}
function slideScr(){if(SL.on&&SL.scr&&ME.lcd&&VP)fetch(`/api/show?s=${S}&p=${enc(VP)}`,{method:'POST'}).catch(()=>{})}
function slideMsg(t){const m=$('vsl');m.textContent=t;m.classList.remove('hide');clearTimeout(m.h);m.h=setTimeout(()=>m.classList.add('hide'),2500)}
$('vbody').addEventListener('click',()=>{if(!SL.on)return;const v=$('viewer');v.classList.add('ctl');clearTimeout(SL.ct);SL.ct=setTimeout(()=>v.classList.remove('ctl'),3000)});
document.addEventListener('fullscreenchange',()=>{if(!document.fullscreenElement&&SL.on)slideStop()});   // left full screen (Esc, back): stops
document.addEventListener('visibilitychange',async()=>{if(SL.on&&document.visibilityState=='visible'&&navigator.wakeLock)try{SL.lock=await navigator.wakeLock.request('screen')}catch(e){}});
function slideFrom(){const g=FILES.filter(x=>!x.d&&IMG.includes(ext(x.n)));if(g.length<2)return;phone(pathOf(g[0].n));slideStart()}

// ---------- a picture's info (its EXIF: date, camera, settings, place) ----------
function exifTags(b){   // {tag: value} of IFD0, the Exif IFD and the GPS IFD of a JPEG's first bytes
 let i=2;
 while(i+4<=b.length&&b[i]==0xFF){const m=b[i+1];if(m==0xD8||m==1||(m>=0xD0&&m<=0xD7)){i+=2;continue}if(m==0xDA||m==0xD9)break;const L=b[i+2]<<8|b[i+3];
  if(m>=0xC0&&m<=0xCF&&m!=0xC4&&m!=0xC8&&m!=0xCC&&i+9<b.length)return Object.assign(R0||{},{_h:b[i+5]<<8|b[i+6],_w:b[i+7]<<8|b[i+8]});
  if(m==0xE1&&b[i+4]==0x45&&b[i+5]==0x78&&b[i+6]==0x69&&b[i+7]==0x66&&!R0){
   const T=i+10,lim=Math.min(b.length,i+2+L)-T,le=b[T]==0x49,out={};
   const g16=o=>le?b[T+o]|b[T+o+1]<<8:b[T+o]<<8|b[T+o+1],g32=o=>(le?b[T+o]|b[T+o+1]<<8|b[T+o+2]<<16|b[T+o+3]<<24:b[T+o]<<24|b[T+o+1]<<16|b[T+o+2]<<8|b[T+o+3])>>>0;
   const SZ=[0,1,1,2,4,8,1,1,2,4,8,4,8];
   const val=e=>{const ty=g16(e+2),n=g32(e+4),sz=(SZ[ty]||1)*n,o=sz>4?g32(e+8):e+8;if(o+sz>lim||n>4096)return null;
    if(ty==2){let t='';for(let k=0;k<n&&b[T+o+k];k++)t+=String.fromCharCode(b[T+o+k]);try{t=decodeURIComponent(escape(t))}catch(x){}return t.trim()}
    const a=[];for(let k=0;k<Math.min(n,8);k++){if(ty==3)a.push(g16(o+2*k));else if(ty==4)a.push(g32(o+4*k));
     else if(ty==5||ty==10){let x=g32(o+8*k),y=g32(o+8*k+4);if(ty==10){x|=0;y|=0}a.push(y?x/y:0)}}
    return a.length==1?a[0]:a};
   const ifd=(at,pre)=>{if(at<8||at+2>lim)return;const n=g16(at);for(let k=0;k<n&&at+14+k*12<=lim;k++){const e=at+2+k*12;out[pre+g16(e).toString(16)]=val(e)}};
   ifd(g32(4),'');if(out['8769'])ifd(out['8769'],'');if(out['8825'])ifd(out['8825'],'g');
   R0=out}
  i+=2+L}
 return R0}
let R0=null;
function sizeOf(b,e){const v=new DataView(b.buffer);
 if(e=='png'&&b.length>24)return[v.getUint32(16),v.getUint32(20)];
 if(e=='webp'&&b.length>30){const k=String.fromCharCode(...b.slice(12,16));
  if(k=='VP8X')return[1+(b[24]|b[25]<<8|b[26]<<16),1+(b[27]|b[28]<<8|b[29]<<16)];
  if(k=='VP8 ')return[v.getUint16(26,true)&0x3fff,v.getUint16(28,true)&0x3fff];
  if(k=='VP8L'){const x=v.getUint32(21,true);return[1+(x&0x3fff),1+(x>>14&0x3fff)]}}
 if(e=='gif'&&b.length>10)return[v.getUint16(6,true),v.getUint16(8,true)];
 if(e=='bmp'&&b.length>26)return[v.getInt32(18,true),Math.abs(v.getInt32(22,true))];
 return null}
async function photoInfo(p){const f=FILES.find(x=>!x.d&&pathOf(x.n)==p);if(!f)return;const e=ext(p),rows=[];
 const dt=s=>{const m=/^(\d{4}):(\d\d):(\d\d) (\d\d):(\d\d)/.exec(s||'');return m?new Date(+m[1],m[2]-1,+m[3],+m[4],+m[5]).toLocaleString([],{dateStyle:'medium',timeStyle:'short'}):''};
 openSheet(`<h2>&#9432; ${esc(f.n)}</h2><div class="sub">Reading the picture's info...</div>`);
 let x=null,wh=null;
 try{const b=new Uint8Array(await(await fetch(rawU(p),{headers:{Range:'bytes=0-131071'}})).arrayBuffer());
  if(e=='jpg'||e=='jpeg'){R0=null;x=exifTags(b)||{};if(x._w)wh=[x._w,x._h];if(x['112']>=5&&wh)wh=[wh[1],wh[0]]}else wh=sizeOf(b,e)}catch(err){}
 x=x||{};
 const taken=dt(x['9003']||x['132']);if(taken)rows.push(['Taken',taken]);
 const mk=x['10f']||'',md=x['110']||'';if(mk||md)rows.push(['Camera',md.toLowerCase().startsWith(mk.toLowerCase())?md:(mk+' '+md).trim()]);
 if(x.a434)rows.push(['Lens',x.a434]);
 const set=[];if(x['829a'])set.push(x['829a']>=1?x['829a']+' s':'1/'+Math.round(1/x['829a'])+' s');if(x['829d'])set.push('f/'+(+x['829d']).toFixed(1));
 if(x['8827'])set.push('ISO '+(Array.isArray(x['8827'])?x['8827'][0]:x['8827']));
 if(x['920a'])set.push((+x['920a']).toFixed(1).replace('.0','')+' mm'+(x.a405&&Math.abs(x.a405-x['920a'])>1?` (${x.a405} mm equiv.)`:''));
 if(typeof x['9209']=='number')set.push(x['9209']&1?'flash':'no flash');
 if(set.length)rows.push(['Settings',set.join(' &middot; ')]);
 if(wh)rows.push(['Size',`${wh[0]} &times; ${wh[1]} px (${(wh[0]*wh[1]/1e6).toFixed(1)} MP)`]);
 const deg=(a,ref)=>Array.isArray(a)&&a.length==3?(a[0]+a[1]/60+a[2]/3600)*(/[SW]/.test(ref||'')?-1:1):null,la=deg(x.g2,x.g1),lo=deg(x.g4,x.g3);
 if(la!=null&&lo!=null&&(la||lo)){const c=la.toFixed(5)+', '+lo.toFixed(5);
  rows.push(['Place',`${c}${typeof x.g6=='number'?` &middot; ${Math.round(x.g6)} m`:''}<br><a href="https://www.openstreetmap.org/?mlat=${la}&mlon=${lo}#map=15/${la}/${lo}" target="_blank" rel="noopener">Open the map</a> <span class="mut">(needs the internet)</span>`])}
 rows.push(['File',`${esc(fmt(f.s))} &middot; ${esc(e.toUpperCase())}`]);
 if(f.t>1e9)rows.push(['Changed',new Date(f.t*1000).toLocaleString([],{dateStyle:'medium',timeStyle:'short'})]);
 rows.push(['Folder',esc(D=='/'?storeLabel(S):D)]);
 openSheet(`<h2>&#9432; ${esc(f.n)}<button class="x" onclick="closeSheet()"></button></h2><table class="itab">${rows.map(r=>`<tr><td>${r[0]}</td><td>${r[0]=='Camera'||r[0]=='Lens'||r[0]=='Taken'?esc(r[1]):r[1]}</td></tr>`).join('')}</table>`+
  (!x['132']&&!x['9003']&&(e=='jpg'||e=='jpeg')?'<div class="sub">No camera info in this picture.</div>':''))}
$('vbody').addEventListener('touchstart',e=>{swX=e.touches[0].clientX;swY=e.touches[0].clientY},{passive:true});
$('vbody').addEventListener('touchend',e=>{if(!VG.length||e.touches.length)return;const t=e.changedTouches[0],dx=t.clientX-swX,dy=t.clientY-swY;
 if(Math.abs(dx)>60&&Math.abs(dx)>1.5*Math.abs(dy)&&!(window.visualViewport&&visualViewport.scale>1.05))vstep(dx<0?1:-1)});
function closeV(){slideStop();clearInterval(phTimer);VG=[];VPRE=null;fetch('/api/phone?off=1',{method:'POST'});$('vbody').innerHTML='';$('viewer').classList.add('hide');VP=null}
function clip(p,copy){CB={s:S,ps:[p],copy};clipBar();toast('Open the folder where it should go, then press Paste here')}
const cbName=()=>CB.ps.length>1?CB.ps.length+' items':CB.ps[0].split('/').pop();
function clipBar(){const b=$('clipbar');if(!CB||SELM){b.classList.add('hide');return}b.classList.remove('hide');
 $('cliptxt').textContent=(CB.copy?'Copy ':'Move ')+cbName()+(W?'':' (can\'t write here)');$('pastebtn').disabled=!W}
async function paste(){const c=CB,n=c.ps.length;let bad=0,txt='';
 for(let k=0;k<n;k++){toast((c.copy?'Copying':'Moving')+(n>1?` ${k+1} of ${n}`:'')+'...',0,1);
  const r=await fetch(`/api/move?s=${c.s}&p=${enc(c.ps[k])}&ds=${S}&dd=${enc(D)}&copy=${c.copy?1:0}`,{method:'POST'}).catch(()=>null);
  const t=r?await r.text():'Board not reachable';if(!r||!r.ok){bad++;txt=t;if(r&&r.status==401){openLogin();break}}else if(n==1)txt=t}
 toast(n==1?txt:bad?`${n-bad} done, ${bad} not: ${txt}`:`${n} ${c.copy?'copied':'moved'}`,!!bad);
 if(!bad&&!c.copy)CB=null;load()}
async function ren(p){const o=p.split('/').pop(),n=await ask('Rename','','Rename',0,o);if(!n||n==o)return;await post(`/api/rename?s=${S}&p=${enc(p)}&n=${enc(n)}`);load()}
async function del(p,dir){const n=p.split('/').pop();if(await ask('Move '+n+' to the Trash?',(dir?'The folder and everything in it. ':'')+'You can restore it from the Trash for 30 days.','Move to Trash',1)===null)return;await post(`/api/del?s=${S}&p=${enc(p)}`);load()}
// ---------- Shred (microSD only): written over with random data, then deleted; not in the Trash ----------
async function shred(ps,dir){const n=ps.length;
 if(await ask(n>1?`Shred ${n} items?`:'Shred '+ps[0].split('/').pop()+'?',(dir?'The folders with everything in them. ':'')+'Written over with random data and deleted: no Trash, no way back, and recovery programs can\'t find it any more. Copies made earlier are not touched.','Shred',1)===null)return;
 let bad=0,why='';
 for(const p of ps){const r=await fetch(`/api/del?s=0&shred=1&p=${enc(p)}`,{method:'POST'}).catch(()=>null);if(!r||!r.ok){bad++;why=r?await r.text():'Board not reachable';if(r&&r.status==401){openLogin();break}}}
 load();if(bad)toast(`${bad} not shredded: ${why}`,1);if(bad<n)shredWait(bad)}
function selShred(){const fs=selF();selMode(0);shred(fs.map(f=>pathOf(f.n)),fs.some(f=>f.d))}
let shT=0;
async function shredWait(bad){clearTimeout(shT);if(bad)await sleep(3500);
 const j=await fetch('/api/shred',{cache:'no-store'}).then(r=>r.ok?r.json():null).catch(()=>null);
 if(j&&!j.busy){toast(j.err?'Shred: '+j.err:'Shredded',!!j.err);return}
 if(j)toast('Shredding... '+(j.pct?j.pct+'% of this file':'')+' (it goes on by itself)',0,1);
 shT=setTimeout(shredWait,1500)}
// ---------- turning a picture ----------
// JPEG: without touching the picture, only its EXIF orientation changes (a few bytes, /api/edit);
// a JPEG without one gets it. PNG and WebP are turned here and saved again (PNG stays lossless).
const ROTX=['jpg','jpeg','png','webp'],VER={};
const rawU=p=>`/raw?s=${S}&p=${enc(p)}`+(VER[p]?'&v='+VER[p]:'');
// orientation = turned k quarters clockwise, after a mirror (m)
const OR=[[0,0],[0,0],[0,1],[2,0],[2,1],[3,1],[1,0],[1,1],[3,0]];
const orOf=(k,m)=>OR.findIndex((x,i)=>i&&x[0]==k&&x[1]==m);
const hex=a=>[...a].map(x=>x.toString(16).padStart(2,'0')).join('');
function jpegTurn(b,dir){   // the edits for /api/edit, or null
 let i=2;
 while(i+4<=b.length&&b[i]==0xFF){const m=b[i+1];if(m==0xD8||m==1||(m>=0xD0&&m<=0xD7)){i+=2;continue}if(m==0xDA||m==0xD9)break;
  const L=b[i+2]<<8|b[i+3];
  if(m==0xE1&&b[i+4]==0x45&&b[i+5]==0x78&&b[i+6]==0x69&&b[i+7]==0x66&&b[i+8]==0&&b[i+9]==0){
   const T=i+10,E=i+2+L;if(E>b.length)return null;const le=b[T]==0x49;
   const g16=o=>le?b[T+o]|b[T+o+1]<<8:b[T+o]<<8|b[T+o+1],g32=o=>(le?b[T+o]|b[T+o+1]<<8|b[T+o+2]<<16|b[T+o+3]<<24:b[T+o]<<24|b[T+o+1]<<16|b[T+o+2]<<8|b[T+o+3])>>>0;
   const p16=v=>le?[v&255,v>>8]:[v>>8,v&255],p32=v=>le?[v&255,v>>8&255,v>>16&255,v>>>24]:[v>>>24,v>>16&255,v>>8&255,v&255];
   const o0=g32(4),n=g16(o0);if(T+o0+2+n*12+4>E)return null;
   for(let k=0;k<n;k++){const e=o0+2+k*12;if(g16(e)==0x0112){const o=OR[g16(e+8)]||OR[1];return[`${T+e+8}:2:${hex(p16(orOf((o[0]+dir+4)%4,o[1])))}`]}}
   // no orientation yet: a new first directory with it, at the end of the EXIF (the old one stays, unused)
   const ents=[];for(let k=0;k<n;k++)ents.push(b.slice(T+o0+2+k*12,T+o0+14+k*12));
   ents.push(new Uint8Array([...p16(0x0112),...p16(3),...p32(1),...p16(orOf((dir+4)%4,0)),0,0]));
   ents.sort((x,y)=>(le?x[0]|x[1]<<8:x[0]<<8|x[1])-(le?y[0]|y[1]<<8:y[0]<<8|y[1]));
   const pad=(E-T)%2,ifd=[...(pad?[0]:[]),...p16(n+1),...ents.flatMap(x=>[...x]),...p32(g32(o0+2+n*12))];
   if(L+ifd.length>65535)return null;
   return[`${i+2}:2:${hex([(L+ifd.length)>>8,(L+ifd.length)&255])}`,`${T+4}:4:${hex(p32(E-T+pad))}`,`${E}:0:${hex(ifd)}`]}
  i+=2+L}
 // no EXIF at all: a small one, right after the start
 return[`2:0:${hex([0xFF,0xE1,0,34,0x45,0x78,0x69,0x66,0,0,0x4D,0x4D,0,0x2A,0,0,0,8,0,1,1,0x12,0,3,0,0,0,1,0,orOf((dir+4)%4,0),0,0,0,0,0,0])}`]}
async function rotate(p,dir){const e=ext(p),f=FILES.find(x=>!x.d&&pathOf(x.n)==p);if(!f||!ROTX.includes(e))return;
 toast('Turning...',0,1);
 try{
  if(e=='jpg'||e=='jpeg'){
   const b=new Uint8Array(await(await fetch(rawU(p),{headers:{Range:'bytes=0-65535'}})).arrayBuffer());
   const eds=jpegTurn(b,dir);if(!eds)throw new Error('This JPEG can\'t be turned here');
   const body=new URLSearchParams();eds.forEach(x=>body.append('e',x));
   const r=await fetch(`/api/edit?s=${S}&p=${enc(p)}`,{method:'POST',body});if(!r.ok)throw new Error(await r.text());
  }else{
   const im=await new Promise((ok,no)=>{const i=new Image();i.onload=()=>ok(i);i.onerror=()=>no(new Error('Can\'t read the picture'));i.src=rawU(p)});
   const w=im.naturalWidth,h=im.naturalHeight,c=document.createElement('canvas');c.width=h;c.height=w;const x=c.getContext('2d');
   x.translate(dir>0?h:0,dir>0?0:w);x.rotate(dir*Math.PI/2);x.drawImage(im,0,0);
   const type=e=='png'?'image/png':'image/webp',bl=await new Promise(r=>c.toBlob(r,type,.95));
   if(!bl||bl.type!=type)throw new Error('This browser can\'t save '+e.toUpperCase()+' pictures');
   const fd=new FormData();fd.append('f',bl,f.n);
   const r=await fetch(`/api/upload?s=${S}&d=${enc(D)}`,{method:'POST',body:fd});const t=await r.text();if(!r.ok)throw new Error(t);
  }
  VER[p]=Date.now();thForget(p);toast(dir>0?'Turned right':'Turned left');
  await load();if(VP==p)phone(p);
 }catch(err){toast(err.message||'Couldn\'t turn it',1)}}
async function thForget(p){const pre=S+'|'+p+'|';for(const k of [...THU.keys()])if(k.startsWith(pre))THU.delete(k);
 const d=await idb();if(d)try{d.transaction('th','readwrite').objectStore('th').delete(IDBKeyRange.bound(pre,pre+'\uffff'))}catch(e){}}
// ---------- Trash: what was deleted, for 30 days ----------
let TR=[];
async function trashSheet(){const r=await fetch(`/api/trash?s=${S}`).catch(()=>null);
 if(!r||!r.ok){toast(r?await r.text():'Board not reachable',1);if(r&&r.status==401)openLogin();return}
 const j=await r.json(),now=Date.now()/1000;TR=j.items.sort((a,b)=>(b.t||now)-(a.t||now));
 const age=t=>{if(!t)return'just now';const d=Math.floor((now-t)/86400);return d<1?'today':d==1?'yesterday':d+' days ago'};
 const from=p=>p.slice(0,p.lastIndexOf('/'))||storeLabel(S),tot=TR.reduce((a,b)=>a+b.s,0);
 let h=`<h2>&#128465; Trash<button class="x" onclick="closeSheet()"></button></h2><div class="sub">${TR.length?`${TR.length} item${TR.length>1?'s':''}${tot?', '+fmt(tot):''} on the ${esc(storeLabel(S))}. Deleted for good after ${j.days} days.`:`Empty. What you delete stays here ${j.days} days, then goes for good.`}</div>`;
 TR.forEach((it,i)=>{h+=`<div class="trow"><span class="ic">${icon(it)}</span><div class="tn"><b>${esc(it.n)}</b><small>from ${esc(from(it.from))} &middot; ${age(it.t)}${it.d?'':' &middot; '+fmt(it.s)}</small></div>`+
  (it.w?`<button class="btn" onclick="trashOp('restore',${i})">Restore</button><button class="btn" title="Delete for good" onclick="trashOp('del',${i})">&#10005;</button>`:'')+'</div>'});
 if(TR.some(x=>x.w))h+=`<div class="btns"><button class="btn dan" onclick="trashEmpty()">Empty the Trash</button></div>`;
 openSheet(h)}
async function trashOp(op,i){const it=TR[i];
 if(op=='del'&&await ask('Delete '+it.n+' for good?','This can\'t be undone.','Delete',1)===null)return trashSheet();
 const r=await fetch(`/api/trash/${op}?s=${S}&id=${enc(it.id)}`,{method:'POST'}).catch(()=>null);
 toast(r?await r.text():'Board not reachable',!r||!r.ok);load();trashSheet()}
async function trashEmpty(){if(await ask('Empty the Trash?','Everything in it is deleted for good.','Empty it',1)===null)return trashSheet();
 await post(`/api/trash/empty?s=${S}`);trashSheet()}
// ---------- Download as ZIP (made by the board while it downloads) ----------
async function zipDl(d,names){if(!names.length)return;const b=new URLSearchParams();b.append('s',S);b.append('d',d);names.forEach(n=>b.append('n',n));
 toast('Getting the ZIP ready...',0,1);
 const r=await fetch('/api/zip?check=1',{method:'POST',body:b}).catch(()=>null);
 if(!r||!r.ok){toast(r?await r.text():'Board not reachable',1);if(r&&r.status==401)openLogin();return}
 const j=await r.json(),f=document.createElement('form');f.method='POST';f.action='/api/zip';f.style.display='none';
 for(const [k,v] of b){const i=document.createElement('input');i.type='hidden';i.name=k;i.value=v;f.appendChild(i)}
 document.body.appendChild(f);f.submit();f.remove();
 const min=Math.ceil(j.bytes/300000/60);
 toast(`ZIP: ${j.files} item${j.files>1?'s':''}, ${fmt(j.bytes)}. It is made while it downloads`+(min>1?` (about ${min} min)`:'')+'.')}
function zipHere(){if(D=='/')zipDl('/',FILES.map(f=>f.n));else zipDl(D.replace(/\/[^/]+$/,'')||'/',[D.split('/').pop()])}
async function mkdir(){const n=await ask('New folder','','Create',0,'');if(!n)return;await post(`/api/mkdir?s=${S}&p=${enc(pathOf(n))}`);load()}
// ---------- upload: one queue, one file at a time (the board takes one request at a time) ----------
// Each file keeps the folder it was chosen for. A broken connection or a board that stops
// answering (nothing sent for 30 s) is tried again twice; what still fails is listed at the end
// with "Try again". The screen is kept on while uploading (a phone asleep drops the upload).
let UPQ=[],UPF=[],upRun=false,upLock=null;
function uploadBlob(it,i,n){return new Promise(res=>{const f=it.f,x=new XMLHttpRequest(),fd=new FormData();fd.append('f',f,f.name);
 const t=$('toast');toast(`Uploading ${n>1?`(${i}/${n}) `:''}${f.name}${it.try?' (again)':''}`,0,1);t.insertAdjacentHTML('beforeend','<progress max="100" value="0"></progress>');
 let last=Date.now();const wd=setInterval(()=>{if(Date.now()-last>30000)x.abort()},2000);
 const end=(ok,msg,again)=>{clearInterval(wd);res({ok,msg,again})};
 x.upload.onprogress=e=>{last=Date.now();const pr=t.querySelector('progress');if(pr)pr.value=e.loaded/e.total*100};
 x.onload=()=>end(x.status==200,x.responseText.replace(/^Error: /,''),x.status>=500&&x.status!=507&&!/full/.test(x.responseText));
 x.onerror=()=>end(false,'the connection broke off',true);
 x.onabort=()=>end(false,'the board stopped answering',true);
 x.open('POST',`/api/upload?s=${it.s}&d=${enc(it.d)}`);x.send(fd)})}
function upload(files){files=[...files];$('up').value='';if(!files.length)return;
 UPQ.push(...files.map(f=>({f,s:S,d:D,try:0})));if(!upRun)upGo()}
async function upKeepOn(){if(upRun&&!upLock&&navigator.wakeLock&&document.visibilityState=='visible')try{upLock=await navigator.wakeLock.request('screen');upLock.onrelease=()=>{upLock=null}}catch(e){}}
async function upGo(){upRun=true;upKeepOn();
 const fails=[];let ok=0,k=0,msg='';
 while(UPQ.length){const it=UPQ.shift();k++;
  let r;
  for(;;){r=await uploadBlob(it,k,k+UPQ.length);if(r.ok||!r.again||it.try>=2)break;
   it.try++;toast(`${it.f.name}: ${r.msg}. Trying again...`,1,1);await new Promise(z=>setTimeout(z,it.try*3000))}
  if(r.ok){ok++;msg=r.msg}else fails.push({...it,msg:r.msg})}
 upRun=false;try{upLock&&upLock.release()}catch(e){}upLock=null;
 load();
 if(fails.length)upFailed(fails,ok);else toast(k>1?`${ok} files uploaded`:msg)}
function upFailed(f,ok){UPF=f;toast('');
 openSheet(`<h2>&#9888; ${f.length} file${f.length>1?'s':''} not uploaded<button class="x" onclick="closeSheet()"></button></h2><div class="sub">${ok?ok+' uploaded, these not. ':''}A weak Wi-Fi or a phone that went to sleep can break an upload: they can be sent again.</div>`+
  f.map(x=>`<div class="trow"><span class="ic">&#9888;</span><div class="tn"><b>${esc(x.f.name)}</b><small>${fmt(x.f.size)} &middot; ${esc(x.msg)}</small></div></div>`).join('')+
  `<div class="btns"><button class="btn pri" onclick="upRetry()">Try again</button></div>`)}
function upRetry(){closeSheet();UPQ.push(...UPF.map(x=>({f:x.f,s:x.s,d:x.d,try:0})));UPF=[];if(!upRun)upGo()}
document.addEventListener('visibilitychange',upKeepOn);
addEventListener('beforeunload',e=>{if(upRun){e.preventDefault();e.returnValue=''}});
// drag and drop files onto the page (computer)
document.addEventListener('dragover',e=>{if(W){e.preventDefault();$('app').classList.add('drop')}});
document.addEventListener('dragleave',e=>{if(!e.relatedTarget)$('app').classList.remove('drop')});
document.addEventListener('drop',e=>{$('app').classList.remove('drop');if(W&&e.dataTransfer.files.length){e.preventDefault();upload(e.dataTransfer.files)}});

// ---------- per-folder permissions ----------
async function acl(){const a=await(await fetch(`/api/acl?s=${S}&p=${enc(D)}`)).json();
 openSheet(`<h2>Permissions<button class="ib x" onclick="closeSheet()">&#10005;</button></h2><div class="sub">${esc(storeLabel(S))} ${esc(D)} and everything inside it</div>`+
  a.map(x=>`<div class="prow"><span>${x.u?esc(x.u):'<i>Not logged in</i>'}</span><select onchange='setAcl(${JSON.stringify(x.u)},this.value)'>`+
  (D=='/'?'':`<option value="-1"${x.r<0?' selected':''}>Same as parent (${LV[x.e]})</option>`)+
  [0,1,2].map(v=>`<option value="${v}"${x.r==v?' selected':''}>${LV[v]}</option>`).join('')+'</select></div>').join('')+
  (a.length<2?'<p class="help">To give different people different access, add users in Settings &rarr; Users.</p>':'')+'<p class="help">The master always sees everything.</p>')}
async function setAcl(u,v){await post(`/api/acl?s=${S}&p=${enc(D)}&u=${enc(u)}&v=${v}`)}

// ---------- board screen ----------
let briT;
async function scr(q){const r=await fetch('/api/screen?'+q,{method:'POST'});if(!r.ok)toast(await r.text(),1);await loadScr()}
async function loadScr(){const r=await fetch('/api/screen');if(!r.ok)return;SCR=await r.json();$('bri').value=SCR.bri;$('briv').textContent=SCR.bri+'%';$('flt').value=SCR.flt;
 $('aof').value=SCR.aof;$('aofh').textContent=(SCR.aof==0?(SCR.usb?'Auto: never now, a computer is connected to the USB port. ':'Auto: 1 minute now, no computer on the USB port (battery or charger: the board can\'t tell them apart). '):'')+(SCR.aof==1?'':'Counted from the last tap on this page (or in an app). ')+(SCR.eink?'E-ink: the paper changes page every minute (a logo, then the statistics); past this time it goes back to the logo and stays. A tap, or the BOOT button, starts the pages again.':'A tap, or the BOOT button, switches it back on.');
 $('viz').value=SCR.viz||0;$('clk').value=SCR.clk;$('clkh').textContent=(SCR.clk==1?'Two pages among the statistics. ':'')+(SCR.now.trim()?'Board clock: '+SCR.now+'. ':'The board clock is not set yet. ')+'It is set by your phone when it opens this page, and from the internet when the board is on the home Wi-Fi.';
 $('einknote').classList.toggle('hide',!SCR.eink);$('remote').classList.toggle('hide',!!SCR.eink);if(SCR.eink)$('mondisp').classList.add('hide');
 $('pwr').textContent=SCR.on?'Turn off':'Turn on';$('blp').value=SCR.blp;$('bla').value=SCR.bla;setTheme(SCR.thm,0)}
function bright(v){$('briv').textContent=v+'%';clearTimeout(briT);briT=setTimeout(()=>scr('bri='+v),150)}
function power(){scr('on='+(SCR.on?0:1))}
function openMon(){openTpl('tplMon');$('mondisp').classList.toggle('hide',!(ME.admin||ME.base>=2));$('fliprow').classList.toggle('hide',!ME.admin);loadScr();loadLogos()}
// intro logos: built in + the .qlg files in /.sys/logos on the microSD
async function loadLogos(){const r=await fetch('/api/logos').catch(()=>null);if(!r||!r.ok)return;const j=await r.json();let i=0;
 const nm=n=>n.replace(/\.qlg$/i,'').replace(/^\d+-/,'').replace(/-/g,' ');
 let h='<div class="prow"><select id="lgsel" style="flex:1">'+j.built.map(n=>`<option value="${i++}">${esc(n)}</option>`).join('')+
  j.files.map(f=>`<option value="${i++}">${esc(nm(f.n))}</option>`).join('')+
  '</select><button class="btn pri" onclick="post(\'/api/logos/play?i=\'+$(\'lgsel\').value)">&#9654; Show</button></div>';
 h+=`<p class="help">${j.built.length+j.files.length} logos: ${j.built.length} built in, ${j.files.length} on the microSD${j.sd?'':' (no card in the board)'}. To remove one, delete its file from the card (<b>/.sys/logos</b>).</p>`;
 if(ME.admin&&j.sd)h+='<label class="btn pri" style="display:block;text-align:center">Add logos (.qlg)<input type="file" accept=".qlg" multiple class="hide" onchange="addLogos(this.files)"></label>';
 $('logos').innerHTML=h}
async function addLogos(fl){for(const f of fl){toast('Copying '+f.name+'...',0,1);const fd=new FormData();fd.append('f',f,f.name);
 const r=await fetch('/api/logos/add',{method:'POST',body:fd}).catch(()=>null);toast(r?await r.text():'Board not reachable',!r||!r.ok);if(!r||!r.ok)break}loadLogos()}
const TH=[['Green','#00ff41','#d6ffe0','#000800','#041204','#0c3014','#5f9a6c'],['Blue','#3d8bff','#dce9ff','#00050f','#06101e','#102446','#6a86b8'],
 ['White','#ffffff','#f2f2f2','#0b0b0b','#161616','#2c2c2c','#9a9a9a'],['Pink','#ff50aa','#ffe0f0','#100a0e','#1c1219','#3a2232','#a07890'],
 ['Orange','#ffa53a','#fff0dc','#100c08','#1c1610','#3a2a18','#a08664'],['Red','#ff2a2a','#ffe2e0','#100808','#1c1010','#3a1c1c','#a06a6a']];
function setTheme(i,send){const t=TH[i]||TH[0],r=document.documentElement.style;
 [['--acc',1],['--fg',2],['--bg',3],['--card',4],['--line',5],['--mut',6]].forEach(([k,j])=>r.setProperty(k,t[j]));
 document.querySelector('meta[name=theme-color]').content=t[3];
 document.querySelectorAll('#themes button').forEach((b,j)=>b.classList.toggle('on',j==i));if(send)scr('thm='+i)}
$('themes').innerHTML=TH.map((t,i)=>`<button style="background:${t[1]}" title="${t[0]}" onclick="setTheme(${i},1)"></button>`).join('');
const K=['drv','w','h','c1','r1','c2','r2','rot','ips','bgr'];
function preset(v){if(v)v.split(',').forEach((x,i)=>$(K[i]).value=x);einkOpts()}
async function flipLcd(){if(await post('/api/lcdflip'))$('rot').value=$('rot').value^2}
async function applyLcd(){toast('Restarting the screen...',0,1);await post('/api/lcd?'+K.map(k=>k+'='+$(k).value).join('&')+
 ($('drv').value==2?'&ebsy='+$('ebsy').value+'&eik='+(($('eikr').checked?1:0)|($('eiky').checked?2:0)):''))}
function einkOpts(){$('einkopts').classList.toggle('hide',$('drv').value!=2);$('blsec').classList.toggle('hide',$('drv').value==2)}   // e-ink has no light


// ---------- login ----------
function openLogin(){openSheet(`<h2>Log in</h2><form id="lf"><input id="ln" placeholder="Name" autocomplete="username" autocapitalize="none" style="margin:6px 0">
 <input id="lp" type="password" placeholder="Password" autocomplete="current-password" style="margin:6px 0">
 <div class="btns"><button type="button" class="btn" onclick="closeSheet()">Cancel</button><button class="btn pri">Log in</button></div></form>`);
 $('lf').onsubmit=async e=>{e.preventDefault();const r=await fetch(`/os/login?n=${enc($('ln').value)}&pw=${enc($('lp').value)}`,{method:'POST'});
  toast(await r.text(),!r.ok);if(r.ok){closeSheet();await me();load()}};$('ln').focus()}
function userBtn(){
 if(!ME.master)return toast('No accounts yet: everyone has full access. Create the master in Settings.');
 if(!ME.logged)return openLogin();
 openSheet(`<h2>&#128100; ${esc(ME.u)}</h2><div class="sub">${ME.admin?'Master':LV[ME.base]}</div>
  <div class="btns"><button class="btn" onclick="closeSheet()">Close</button><button class="btn pri" onclick="logout()">Log out</button></div>`)}
async function logout(){closeSheet();await post('/os/logout');await me();load()}

// ---------- settings ----------
function stab(t){document.querySelectorAll('#sheet .tabs button').forEach(b=>b.classList.toggle('on',b.dataset.t==t));
 document.querySelectorAll('#sheet [data-p]').forEach(p=>p.classList.toggle('hide',p.dataset.p!=t))}
async function sysInfo(){const r=await fetch('/os/info');if(!r.ok)return;const i=await r.json(),kb=b=>(b/1024).toFixed(1)+' KB';
 $('sysinfo').innerHTML=`${esc(i.os)} on ${esc(i.board||'')} &middot; running <b>${esc(i.name)}</b> &middot; up ${Math.floor(i.uptime/3600)}h ${Math.floor(i.uptime/60)%60}m<br>`+
  `RAM free <b>${kb(i.heap)}</b> of ${kb(i.total)} (lowest ${kb(i.min)}, largest block ${kb(i.block)}) &middot; CPU ${i.cpu}%<br>`+
  'Used at start: '+i.boot.map(x=>`${esc(x.w)} ${kb(x.b)}`).join(', ')+
  (i.crash?`<br><span style="color:var(--red)">Last crash: ${esc(i.crash)}</span> <a style="color:var(--acc);cursor:pointer" onclick="post('/api/crash').then(sysInfo)">clear</a>`:'');certInfo()}
// The certificates of the board's HTTPS calls (certs.h): a few in the firmware, the whole list on the microSD
// (the phone downloads it from GitHub: tools/certs.py made it from the framework's list)
const CERTS_RAW='https://raw.githubusercontent.com/Zapirio/QuasiOS/main/assets/certs/roots.bin';
async function certInfo(){const j=await fetch('/api/certs').then(r=>r.ok&&r.json()).catch(()=>null);if(!j||!$('crtl'))return;
 $('crtl').innerHTML=`Certificates of the sites (HTTPS): ${j.builtin} common ones in the firmware, ${j.card?`<b>${j.card}</b> in the list on the microSD`:'<b>no list on the microSD</b> (a site with a rarer one can\'t be called)'}${j.found?`, ${j.found} taken from it`:''}.`+
  (j.miss?` <span style="color:var(--red)">Last one missing: ${esc(j.miss)}.</span>`:'')+(j.sd&&ME.admin?` <a href="#" onclick="certSave();return false" style="color:var(--acc)">${j.card?'Update':'Save'} the list on the microSD</a>.`:'')}
async function certSave(){toast('Downloading the certificates from GitHub...',0,1);
 try{const r=await fetch(CERTS_RAW,{cache:'no-store'});if(!r.ok)throw 'GitHub answered '+r.status;
  const fd=new FormData();fd.append('f',await r.blob(),'roots.bin');const u=await fetch('/api/certs',{method:'POST',body:fd});const t=await u.text();if(!u.ok)throw t;toast(t);certInfo()}
 catch(e){toast(typeof e=='string'?e:'No internet on this device?',1)}}
async function clients(nm){if(nm)$('clisub').textContent='Asking the devices their names...';
 const r=await fetch('/api/clients'+(nm?'?names=1':''),{cache:'no-store'});if(!r.ok)return;const d=await r.json();
 const bars=v=>v>=-55?'&#9602;&#9604;&#9606;&#9608;':v>=-67?'&#9602;&#9604;&#9606;':v>=-78?'&#9602;&#9604;':'&#9602;',ago=s=>s<60?'just now':Math.floor(s/60)+' min ago';
 $('clisub').textContent=d.mode=='sta'?'The board is on your home network: devices that used the NAS in the last 10 minutes.':'Devices on the board hotspot, and devices that used the NAS in the last 10 minutes.';
 $('clilist').innerHTML=d.list.length?d.list.map(c=>`<div class="crow"><b>${esc(c.n||(c.p?'Phone or tablet':'Unknown device'))}</b>${c.you?'<span class="you">this device</span>':''}
 <small class="mono">${c.ip||'no address yet'}${c.m?' &middot; '+c.m+(c.p?' (private)':''):''}</small>
 <small>${c.hot?'on the hotspot '+bars(c.r)+' ':''}${c.ago>=0?'&middot; used the NAS '+ago(c.ago)+(c.u?' as '+esc(c.u):''):''}</small></div>`).join(''):'<div class="empty">Nobody connected</div>'}
let AU=null;
function loadAud(){fetch('/os/audio',{cache:'no-store'}).then(r=>r.ok?r.json():null).then(o=>{if(!o)return;AU=o;const c=o.i2s,opt=(l,v)=>'<option value="-1">-</option>'+l.map(p=>`<option value="${p}"${p==v?' selected':''}>GPIO${p}</option>`).join('');
 $('aub').innerHTML=opt(o.free,c.b);$('auw').innerHTML=opt(o.free,c.w);$('aud').innerHTML=opt(o.free,c.d);$('aui').innerHTML=opt(o.free.concat(o.inonly),c.i);
 const has=o.outs.some(x=>x.id==o.def);$('auo').innerHTML=o.outs.map(x=>`<option value="${x.id}"${x.id==o.def?' selected':''}>${esc(x.name)}</option>`).join('')+(has?'':`<option value="${esc(o.def)}" selected>${o.def=='bt'?'Bluetooth speaker':esc(o.def)} (not connected now)</option>`);
 $('auon').textContent=has?'':'While it is not there, the phone plays.';
 $('ausug').classList.toggle('hide',!o.sug);const on=c.b>=0&&c.w>=0;$('aust').textContent=on&&(c.d>=0||c.i>=0)?'On: '+[c.d>=0?'speaker':'',c.i>=0?'microphone':''].filter(x=>x).join(' and ')+'.':'No audio.'}).catch(()=>{})}
let CMPT=0,CMPS=-1;
function loadCmp(){fetch('/os/companion',{cache:'no-store'}).then(r=>r.ok?r.json():null).then(o=>{if(!o)return;['cmpbox','cmpadv'].forEach(i=>$(i).classList.remove('hide'));clearTimeout(CMPT);
 const S=['not connected','connecting...','connected','playing'],on=o.up||o.asleep,kept=on&&o.bt.mac!='00:00:00:00:00:00';
 $('cmpdev').innerHTML=o.asleep?'<b>In standby</b>: '+esc(o.name+' '+o.ver)+' &middot; MAC '+esc(o.mac)+'<br>It sleeps while nothing needs it (it uses almost no power) and this board wakes it when you play on the Bluetooth speaker, search for one, or an app runs a job there.'
  :o.up?'<b>Connected</b>: '+esc(o.name+' '+o.ver)+' &middot; MAC '+esc(o.mac)+(o.heap?' &middot; free RAM '+Math.round(o.heap/1024)+' KB':'')+'<br>It gives this board Bluetooth Classic (speakers, headphones) and runs the heavy Lua jobs of the apps. Bluetooth: '+(kept?esc(o.bt.name||o.bt.mac)+', '+S[o.bt.state]:'no speaker yet')+'.'
  :'<b>Not connected</b>. A classic ESP32 with the QuasiOS Companion firmware, wired to this board (its RX2/TX2 to GPIO'+o.tx+'/GPIO'+o.rx+', and GND), adds Bluetooth speakers and headphones. Check its power and the wires.';
 ['cmpscan','cmpdis','cmpfor'].forEach(i=>$(i).classList.toggle('hide',!on));
 if(!on){$('cmpst').textContent='The QuasiOS Companion (the classic ESP32 for Bluetooth) doesn\'t answer: see Advanced settings.';$('cmplist').innerHTML='';return}
 $('cmpst').innerHTML='Speaker: '+(kept?'<b>'+esc(o.bt.name||o.bt.mac)+'</b>, '+S[o.bt.state]+(o.bt.state>=2?'. Choose it above, as the output.':''):'none yet. The first time: put the speaker in pairing mode (its light blinks fast), then <b>Search for speakers</b> and <b>Connect</b>. Then it comes back by itself.')+(o.scanning?' Searching...':'')+(o.asleep?' (The Companion is in standby: it wakes when needed.)':'');
 $('cmpdis').classList.toggle('hide',o.bt.state<1);$('cmpfor').classList.toggle('hide',!kept);
 const L=o.found.filter(f=>f.name||f.audio).sort((a,b)=>b.audio-a.audio||b.rssi-a.rssi);
 $('cmplist').innerHTML=L.map(f=>`<div class="row"><span class="ic">${f.audio?'&#128266;':'&#128241;'}</span><span class="nm">${esc(f.name||f.mac)}</span><span class="sz">${f.rssi} dBm</span><button class="btn" onclick="cmpDo('connect','${f.mac}')">Connect</button></div>`).join('')||(o.scanning?'':'<div class="empty">The Bluetooth devices nearby show here</div>');
 if(o.bt.state!=CMPS){CMPS=o.bt.state;loadAud()}
 if(o.scanning||o.bt.state==1)CMPT=setTimeout(loadCmp,1500)}).catch(()=>{})}
async function cmpDo(a,d){const r=await fetch('/os/companion',{method:'POST',body:new URLSearchParams({a,d:d||''})}).catch(()=>null);toast(r?await r.text():'Board not reachable',!r||!r.ok);setTimeout(loadCmp,900)}
async function saveOut(){const r=await fetch('/os/audio/out',{method:'POST',body:new URLSearchParams({k:$('auo').value})}).catch(()=>null);toast(r?await r.text():'Board not reachable',!r||!r.ok);loadAud()}
function sugAud(){const g=AU.sug;$('aub').value=g.b;$('auw').value=g.w;$('aud').value=g.d;$('aui').value=g.i}
async function saveAud(){const r=await fetch('/os/audio',{method:'POST',body:new URLSearchParams({b:$('aub').value,w:$('auw').value,d:$('aud').value,i:$('aui').value,k:AU?AU.i2s.k:0})}).catch(()=>null);
 toast(r?await r.text():'Board not reachable',!r||!r.ok);loadAud()}
function openSet(tab){openTpl('tplSet');stab(tab||'net');users();sysInfo();loadAud();loadCmp();if(tab=='dev')devices();
 fetch('/api/lcd').then(r=>r.json()).then(L=>{
  if($('blp').options.length<2){(L.pins||[]).forEach(p=>['blp','ebsy'].forEach(s=>$(s).insertAdjacentHTML('beforeend',`<option value="${p}">GPIO${p}</option>`)));loadScr()}   // the free pins of this board
  K.forEach(k=>$(k).value=L[k]);if(L.ebsy>=0&&!$('ebsy').querySelector(`option[value="${L.ebsy}"]`))$('ebsy').insertAdjacentHTML('beforeend',`<option value="${L.ebsy}">GPIO${L.ebsy}</option>`);$('ebsy').value=L.ebsy;$('eikr').checked=L.eik&1;$('eiky').checked=L.eik&2;einkOpts()})}
const ST=['Hotspot is on','Joining the home network...','Connected to the home network','Home network not found: backup hotspot is on'];
function scrMode(v){if(!confirm('The board will reboot to apply this. Continue?')){$('scrm').value=ME.scr;return}post('/api/scrmode?v='+v)}
function nmv(){const c=document.querySelector('input[name=nm]:checked');$('nmsta').classList.toggle('hide',!c||c.value!='1')}
// Weather and Traffic: when the board can't ask by itself (its own hotspot), this page asks Open-Meteo
// (and TomTom, only for the master: the call holds the key) with this device's internet and gives the
// answer to the board (weather.h, traffic.h). Every 5 minutes while open.
let WXT=0;async function wxFeed(){try{const w=await(await fetch('/api/wx/need')).json();if(w.url){const r=await fetch(w.url);if(r.ok)await fetch('/api/wx/feed',{method:'POST',body:await r.text()})}}catch(e){}
 if(ME&&ME.admin)try{const w=await(await fetch('/api/trf/need')).json();if(w.url){const r=await fetch(w.url);if(r.ok)await fetch('/api/trf/feed?i='+w.i,{method:'POST',body:await r.text()})}}catch(e){}}
async function me(){
 ME=await(await fetch('/api/me')).json();
 if(!WXT){WXT=setInterval(wxFeed,300000);setTimeout(wxFeed,3000)}
 $('t0').textContent='microSD'+(ME.sdname?': '+ME.sdname:'');
 $('userbtn').innerHTML=!ME.master?'&#128100;':ME.logged?'&#128100;<span class="un"> '+esc(ME.u)+'</span>':'&#128100;<span class="un"> Log in</span>';
 $('userbtn').title=ME.logged?'Logged in as '+ME.u:'Log in';
 $('setbtn').classList.toggle('hide',!ME.admin);$('appbtn').classList.toggle('hide',!ME.admin);
 document.querySelectorAll('.lcd').forEach(e=>e.classList.toggle('hide',!ME.lcd));
 let w='';
 if(!ME.master)w+='<div class="warn">&#9888;<b>No password set: anyone connected can change everything.</b><button onclick="openSet(\'acc\')">Fix</button></div>';
 else if(ME.admin&&ME.defap)w+='<div class="warn">&#9888;<b>The hotspot still has its factory password.</b><button onclick="openSet()">Change</button></div>';
 $('warns').innerHTML=w;
 loadScr();
 if(!ME.admin)return;
 $('stast').innerHTML=esc(ST[ME.state]+(ME.staok?` (${ME.sta}, ${ME.staip})`:''))+(ME.state==3?`<br>Couldn't join "${esc(ME.sta)}"${ME.why?': '+esc(ME.why):''}. It tries again by itself every 1-2 minutes${ME.why=='wrong password'?' (with a wrong password, only while nobody uses the hotspot): type it again below and save':''}. <button class="btn" onclick="netRetry()">Try again now</button>`:'');
 document.querySelectorAll('input[name=nm]').forEach(r=>r.checked=r.value==ME.mode);nmv();
 if(ME.sta&&!$('ssids').value)$('ssids').innerHTML=`<option>${esc(ME.sta)}</option>`;
 $('scrm').value=ME.scr;$('lcdopts').classList.toggle('hide',!ME.lcd);
 $('scrst').textContent=ME.lcd?'A screen is in use.':'No screen in use: the board works as a plain NAS. If you connect one, choose "Always on" or reboot.';
 $('apn').value=ME.ap;$('hn').value=ME.host;$('gp').value=ME.guest;$('mn').value=ME.master&&ME.logged?ME.u:'';
 const ips=[ME.host+'.local',ME.staok?ME.staip:null,ME.state!=2?ME.apip:null].filter(x=>x);
 $('davinfo').innerHTML='Open the files from a computer or phone like a network drive. Address:<br>'+ips.map(h=>`<code>http://${h}/dav/</code>`).join('<br>')+
  '<br><br>Sign in with a user name and password. Shares '+(ME.sd?'the microSD':'the internal memory')+'.'+
  '<br><br><b>Windows</b>: File Explorer &rarr; This PC &rarr; Map network drive. If it keeps asking for the password, use WinSCP or RaiDrive.'+
  '<br><b>Mac</b>: Finder &rarr; Go &rarr; Connect to Server (read only; to copy files use Cyberduck or this page).'+
  '<br><b>Linux</b>: <code>dav://'+ips[0]+'/dav/</code><br><b>Phone</b>: any WebDAV app (CX File Explorer, Documents).';
 fetch('/api/davzip').then(r=>r.json()).then(b=>{$('dzip').value=b.on;$('dzip').disabled=!ME.admin}).catch(()=>{});
 fetch('/api/bgfiles').then(r=>r.json()).then(b=>{$('bgf').value=b.on;$('bgf').disabled=!ME.admin;
  $('bgfh').textContent='Only with the light apps ('+b.apps+'): the files stay reachable as a network drive and through download links. Games, the clock and the apps that change the Wi-Fi turn it off. If the app needs its memory, the drive answers "busy" for a moment.'}).catch(()=>{})}
// which apps someone may use: "*" all, "" none, else "id,id"
let UL=[];
const appsSays=a=>a=='*'?'all apps':!a?'no apps':a.split(',').length+' app'+(a.split(',').length>1?'s':'');
async function appsOf(n){const u=UL.find(x=>x.n==n);if(!u)return;
 let ps=[];try{ps=(await(await fetch('/os/procs',{cache:'no-store'})).json()).filter(p=>!p.default)}catch(e){}
 const set=new Set(u.a&&u.a!='*'?u.a.split(','):[]),mode=u.a=='*'?'*':u.a?'some':'';
 const v=await dlg('Apps for '+(n=='*'?'people not logged in':n),`<div class="field">Which apps<select id="am" onchange="document.getElementById('alist').style.opacity=this.value=='some'?1:.35">
  <option value=""${mode==''?' selected':''}>None</option><option value="*"${mode=='*'?' selected':''}>All (also the ones installed later)</option><option value="some"${mode=='some'?' selected':''}>Only the ones ticked</option></select></div>
  <div id="alist" style="max-height:40vh;overflow:auto;opacity:${mode=='some'?1:.35}">${ps.map((p,i)=>`<label style="display:flex;gap:10px;align-items:center;padding:7px 2px"><input type="checkbox" id="ap${i}"${set.has(p.id)?' checked':''}>${esc(p.name)}</label>`).join('')||'<p class="mut">No apps</p>'}</div>
  <p class="mut" style="font-size:.85em">Only while that app runs on the QuasiPC. The files stay as the folder rules say.</p>`,'Save');
 if(!v)return;const a=v.am=='some'?ps.filter((p,i)=>v['ap'+i]).map(p=>p.id).join(','):v.am;
 if(await post(`/api/users?op=apps&n=${enc(n)}&a=${enc(a)}`)!=null)users()}
async function users(){const r=await fetch('/api/users');if(!r.ok)return;UL=await r.json();const J=JSON.stringify;
 const g=UL.find(a=>a.g),u=UL.filter(a=>!a.g);if(g)$('gapps').innerHTML='&#129513; Apps: '+appsSays(g.a);
 $('users').innerHTML=u.map(a=>a.p==3?`<div class="urow"><b>${esc(a.n)}</b><span class="mut">Master</span></div>`:
  `<div class="urow"><b>${esc(a.n)}${a.r?` <small class="mut">+${a.r} folder rules</small>`:''}</b><select onchange='userOp("perm",${J(a.n)},this.value)'>${[1,2,0].map(v=>`<option value="${v}"${v==a.p?' selected':''}>${LV[v]}</option>`).join('')}</select>
  <button class="ib" title="Apps: ${appsSays(a.a)}" onclick='appsOf(${J(a.n)})' style="width:auto;padding:0 8px;font-size:.8em">&#129513; ${appsSays(a.a)}</button><button class="ib" title="Change password" onclick='pwUser(${J(a.n)})'>&#128273;</button><button class="ib" title="Delete user" onclick='delUser(${J(a.n)})'>&#128465;</button></div>`).join('')||'<p class="help">No users yet.</p>'}
// ---------- paired devices ----------
let DV=null,pinT;
async function devices(){const r=await fetch('/api/devices');if(!r.ok)return;DV=await r.json();
 clearTimeout(pinT);$('pinbtn').disabled=!DV.on;
 if(!DV.on){$('pinbox').innerHTML='<div class="warn">&#9888;<b>The ESP Server is off.</b><button onclick="post(\'/api/devices?op=on&v=1\').then(devices)">Turn on</button></div>'}else
 $('pinbox').innerHTML=DV.pin?`<div class="warn" style="background:var(--line);border-color:var(--acc);color:var(--fg)"><b>PIN <span class="mono" style="font-size:1.6em;color:var(--acc)">${DV.pin}</span>
  &middot; valid ${Math.floor(DV.left/60)}:${String(DV.left%60).padStart(2,'0')}</b><button onclick="post('/api/devices?op=close').then(devices)">Stop</button></div>`:'';
 $('pinbtn').textContent=DV.pin?'New PIN':'Pair a device';
 if(DV.pin)pinT=setTimeout(devices,5000);
 $('devch').textContent=DV.ch?' (now channel '+DV.ch+')':'';
 const ago=s=>s<0?'not since the last restart':s<60?'just now':s<3600?Math.floor(s/60)+' min ago':Math.floor(s/3600)+' h ago';
 $('devlist').innerHTML=DV.devices.map((d,i)=>`<div class="urow"><b>${esc(d.n)}${d.en?' <small class="mut">&#128225; ESP-NOW</small>':''}<br><small class="mut">${ago(d.ago)}${d.ip?' &middot; '+esc(d.ip):''}${d.bytes?' &middot; '+fmt(d.bytes)+' received':''}</small></b>
  <span class="pchips"><button class="pchip ${d.p&1?'on':''}" title="May send logs, files and its state" onclick="devPerm(${i},1)">Send</button><button class="pchip ${d.p&2?'on':''}" title="May read the Shared folder" onclick="devPerm(${i},2)">Read</button><button class="pchip ${d.p&4?'on':''}" title="Takes commands and questions from Q Automate (it must be on there too: Q Automate > Connections)" onclick="devPerm(${i},4)">Commands</button></span>
  <button class="ib" title="Open its folder" onclick="openDev(${i})">&#128193;</button><button class="ib" title="Remove" onclick="delDev(${i})">&#128465;</button></div>`).join('')||'<p class="help">No devices yet.</p>'}
async function newPin(){await post('/api/devices?op=pin&p='+$('pperm').value);devices()}
async function devPerm(i,bit){const d=DV.devices[i];await post(`/api/devices?op=perm&n=${enc(d.n)}&p=${d.p^bit}`);devices()}
function openDev(i){closeSheet();S=DV.s;D=DV.root+'/'+DV.devices[i].n;load()}
async function delDev(i){const n=DV.devices[i].n;if(!confirm('Remove '+n+'? It will need to pair again. Its files stay on the NAS.'))return;
 await post('/api/devices?op=del&n='+enc(n));devices()}
async function pwUser(n){const p=prompt('New password for '+n);if(p)await userOp('pw',n,0,p)}
async function delUser(n){if(confirm('Delete user '+n+'?'))await userOp('del',n)}
async function userOp(op,n,p,pw){if(await post(`/api/users?op=${op}&n=${enc(n)}&p=${p||0}&pw=${enc(pw||'')}`)&&op=='add'){$('un').value='';$('upw').value=''}users()}
async function setMaster(){if(await post(`/api/master?n=${enc($('mn').value)}&pw=${enc($('mpw').value)}`)){$('mpw').value='';await me();users();load()}}
async function scan(){toast('Looking for networks...',0,1);const n=await(await fetch('/api/wifi/scan')).json();
 $('ssids').innerHTML='<option value="">Choose a network</option>'+n.sort((a,b)=>b.r-a.r).map(x=>`<option>${esc(x.s)}</option>`).join('');toast(n.length+' networks found')}
async function netRetry(){if(await post('/api/net/retry'))setTimeout(me,35000)}
function saveNet(){const c=document.querySelector('input[name=nm]:checked'),m=c?c.value:'0',s=$('ssids').value,app=$('appw').value,host=($('hn').value||'quasipc').toLowerCase();
 if(m=='1'&&!s)return toast('Choose your home network first (press Scan)',1);
 if(app&&app.length<8)return toast('The hotspot password needs at least 8 characters',1);
 const where=m=='1'?`connect to "${s}" and open http://${host}.local (if it doesn't open, use the address shown on the board's screen or in your router's list of devices)`:`join the Wi-Fi "${$('apn').value}"`+(app?' with the new password':'')+'; this page opens by itself';
 if(!confirm('The board will reboot. Afterwards '+where+'. Continue?'))return;
 const newNet=s&&(s!=ME.sta||$('wpw').value);
 post(`/api/net?mode=${m}&s=${enc(newNet?s:'')}&p=${enc($('wpw').value)}&apn=${enc($('apn').value)}&app=${enc(app)}&host=${enc(host)}`)}

// ---------- apps ----------
// After a restart the phone may join another known Wi-Fi instead of the board's: say how to come back.
function backHint(m){return m.sta?'Not back yet? Check that this phone is on the same Wi-Fi as the board, then reload this page.':
 'Not back yet? The phone may have joined another Wi-Fi. Open its Wi-Fi settings, connect to \u201c'+(m.ap||'QuasiPC')+'\u201d, then open http://'+location.host+' again.'}
let APPL=[];
const CATS=['Basic','Office','Connections','File and Media','Tools','Games'];
const FIRST=['@radio','@vocalino'];   // first in their group (File and Media), when installed   // the games last: the useful things first
// QuasiPets lives inside the NAS: a tile that opens its page (no app switch)
const PETS={id:'pets',feat:'pets',name:'QuasiPets',icon:'&#129370;',desc:'Up to three digital pets that live inside QuasiPC, also while the NAS runs: feed them, play with them, keep them healthy. One can be shown on the board\'s screen. DogC is the first one.',color:'#ff9f1c',cat:'Games',link:'/pets'};
const SHARE={id:'share',feat:'share',name:'Share',icon:'&#128203;',desc:'A board shared by your devices: pin a text, a link or a file on the phone, take it on the computer. Links for guests to a file or a folder (read only, they expire), with their QR code on the board\'s screen. And the Wi-Fi QR, to let guests join without typing the password.',color:'#22d3ee',cat:'File and Media',link:'/share'};
const MUSIC={id:'music',feat:'music',name:'Music',icon:'&#127925;',desc:'The songs of the microSD by title, album, artist and folder, your playlists, and a player with shuffle and repeat. It plays on the phone, or on the board\'s speaker or headphone jack when it has one. The BOOT button pauses (short) or skips (long).',color:'#a78bfa',cat:'File and Media',link:'/music'};
const GALLERY={id:'gallery',feat:'gallery',name:'Gallery',icon:'&#128444;',desc:'The photos and videos of the microSD by month, with thumbnails, a viewer to swipe through them, and your own albums. The thumbnails are made by the phone the first time, then they are there for everyone.',color:'#f472b6',cat:'File and Media',link:'/gallery'};
const SYS={id:'system',name:'System',icon:'&#128200;',desc:'The board at a glance, like a task manager: CPU, RAM, temperature, microSD and internal memory, network and its speed, who is connected, what runs now and what starts at the boot, the chip and the QuasiOS version.',color:'#2ec4b6',cat:'Tools',link:'/system'};
const SPACE={id:'space',feat:'space',name:'Space',icon:'&#128202;',desc:'What fills the microSD: the folders and the biggest files, photos / videos / music..., big files not touched for a year, and the duplicates. Tick and delete to free space.',color:'#ff9f1c',cat:'File and Media',link:'/space'};
const DEVSRV={id:'devsrv',name:'ESP Server',icon:'&#127760;',desc:'Other ESP32 boards (sensors, gadgets, DogC) keep their logs, files and state here, over Wi-Fi or wirelessly with ESP-NOW. Off until you turn it on.',color:'#33d6ff',cat:'Connections',server:1};
const RSTAT={id:'rstat',feat:'rstat',name:'Remote Stats',icon:'&#128223;',desc:'The board\'s screen shows the CPU, RAM, GPU, battery and disks of another device instead of its own: a computer (a small script), an ESP32 board paired with the ESP Server, DogC, or a phone with the page open. Drawn upside down so it isn\'t taken for QuasiPC; when the device stops sending, the screen goes back to QuasiPC by itself.',color:'#4ade80',cat:'Connections',link:'/rstat'};
const MKT={id:'btc',feat:'btc',name:'BTC etc.',icon:'&#8383;',desc:'The price and the candles of Bitcoin on the board\'s screen, and of what else you want to follow (up to 8): crypto, stocks, ETFs, indices, currencies, gold and oil. Among the screen\'s pages, or always on it. Alerts on Telegram when a price goes above or below a limit, or moves too much. Needs the board on a Wi-Fi with internet.',color:'#f7931a',cat:'Office',link:'/btc'};
const WX={id:'weather',feat:'weather',name:'Weather',icon:'&#9925;',desc:'The weather now and the next 3 days for your town on the board\'s screen: among the screen\'s pages, or always on it. From Open-Meteo, free, no account. On the home Wi-Fi the board asks by itself; on its own hotspot a phone with the NAS open (and mobile data) gives it.',color:'#38bdf8',cat:'Basic',link:'/weather'};
const TRF={id:'traffic',feat:'traffic',name:'Traffic',icon:'&#128678;',desc:'How long your trip takes now with the traffic (e.g. Home > Work, up to 2 routes) on the board\'s screen, only in the days and hours you choose. From TomTom, with your free key.',color:'#f59e0b',cat:'Basic',link:'/traffic'};
const NTF={id:'notify',feat:'notify',name:'Notifications',icon:'&#128276;',desc:'The notifications of your phones, computers and boards on the board\'s screen, and the last ones here. Android: with MacroDroid or Tasker; computers and scripts: a link; paired boards: their key. Only the master sees them.',color:'#a855f7',cat:'Connections',link:'/notify'};
const TERM={id:'term',name:'Terminal',icon:'&gt;_',desc:'The command line of QuasiOS: files on the microSD and the internal memory (ls, cd, cat, cp, mv, rm...), memory, Wi-Fi, apps, devices. Only for the master.',color:'#00ff41',cat:'Tools',link:'/term'};
const SCAP={id:'scap',name:'Screen Recorder',icon:'&#127909;',desc:'The board\'s screen, live and big on a phone, tablet or computer, whatever app is open: take a screenshot or record a video (made by the browser). Only for the master.',color:'#ef4444',cat:'Tools',link:'/os/screen'};
const USBX={id:'usbx',name:'USB Transfer',icon:'&#128268;',desc:'Move files between a computer and QuasiPC over the USB cable, with no Wi-Fi: about 250 KB/s to the board and 430 KB/s from it. Works in Chrome or Edge on Windows, macOS and Linux.',color:'#ffb000',cat:'File and Media',usb:1};
const FWUP={id:'fwup',name:'Firmware Update',icon:'&#11014;&#65039;',desc:'Installs a new version of QuasiOS from this page, without the USB cable: choose the update made by the build, the board checks it and restarts with it. The previous version is kept to go back to. Only for the master.',color:'#38bdf8',cat:'Tools',link:'/update'};
const AUTO={id:'auto',feat:'auto',name:'Q Automate',icon:'&#9881;&#65039;',desc:'Rules made by the master: when something happens (a time of day, the free space getting low, a paired device that changes state, sends a value or goes silent...), the board does up to three things (a notification, empty the trash, delete old files, open an app, wake a PC...). Everything stays inside the board.',color:'#34d399',cat:'Tools',link:'/auto'};
const APPUN={id:'appun',name:'App Uninstaller',icon:'&#128465;',desc:'Removes apps made by others (script apps) from the microSD, with their data or without. Only for the master.',color:'#ff5a5a',cat:'Tools',un:1};
const APPDEV={id:'appdev',name:'App Developer',icon:'&#128736;',desc:'For whoever makes apps: opens the folder where each app keeps its data and files on the board. Only for the master.',color:'#40c8ff',cat:'Tools',dev:1};
const APPINST={id:'appinst',name:'App Installer',icon:'&#128230;',desc:'Installs apps made by others (script apps): choose the app\'s .zip file, or its folder, and confirm what it may do.',color:'#c77dff',cat:'Tools',inst:1};
async function openApps(){if(ME.admin)fetch('/api/fw/state').then(r=>r.ok&&r.json()).then(j=>{if(j&&j.rel&&j.rel.newer&&!/new/.test(FWUP.name)){FWUP.name+=' \u2022 new';}}).catch(()=>{});const FT=await fetch('/api/feat').then(r=>r.json()).catch(()=>({}));for(const x of [PETS,GALLERY,MUSIC,SHARE,SPACE,AUTO,RSTAT,MKT,WX,TRF,NTF])x.off=!FT[x.id];APPL=[MKT,WX,TRF,PETS,GALLERY,MUSIC,SHARE,DEVSRV,RSTAT,USBX,...(ME.admin?[SYS,NTF,AUTO,APPINST,APPUN,APPDEV,FWUP,SCAP,TERM]:[]),...(await(await fetch('/os/procs')).json()).filter(x=>!x.default)];
 APPL.forEach(x=>{if(x.cat=='File management'||x.cat=='Media')x.cat='File and Media'});   // the old names (apps made before 1.0.5)
 AQ='';openSheet(`<h2>Apps<button class="ib" id="aorgb" title="Organize: favourites and groups" onclick="AEDIT=!AEDIT;drawApps()">&#9998;</button><button class="ib x" onclick="AEDIT=0;closeSheet()">&#10005;</button></h2>
 <input class="asrch" id="aq" type="search" placeholder="&#128269; Search apps" autocomplete="off" oninput="AQ=this.value;drawApps()"><div id="apb"></div><button class="btn bclose" onclick="AEDIT=0;closeSheet()">&#10005; Close</button>`);drawApps()}
// ---- the apps page: search, favourites, groups. The layout is this device's (localStorage "apporg"):
// {fav:[ids], groups:[{n:name, a:[ids]}]}. No groups saved: the categories of the apps (CATS).
// Apps not placed in a saved group go to the group with their category's name (made if missing).
let AORG=(()=>{try{return JSON.parse(localStorage.getItem('apporg'))||{}}catch(e){return {}}})(),AEDIT=0,AQ='';
function orgSave(){localStorage.setItem('apporg',JSON.stringify(AORG))}
function aGroups(){const byId=new Map(APPL.map((x,i)=>[x.id,i])),used=new Set(),out=[];
 for(const g of AORG.groups||[]){const l=g.a.filter(id=>byId.has(id)&&!used.has(id));l.forEach(id=>used.add(id));out.push({n:g.n,l:l.map(id=>byId.get(id))})}
 for(const c of [...new Set([...CATS.slice(0,-1),...APPL.map(x=>x.cat),'Games'])]){   // the games last: the useful things first
  const l=APPL.map((x,i)=>[x,i]).filter(([x])=>x.cat==c&&!used.has(x.id)).sort((a,b)=>FIRST.includes(b[0].id)-FIRST.includes(a[0].id)).map(a=>a[1]);
  const g=out.find(g=>g.n==c);if(g)g.l.push(...l);else if(l.length)out.push({n:c,l})}
 return out}
function orgFix(){AORG.groups=aGroups().map(g=>({n:g.n,a:g.l.map(i=>APPL[i].id)}))}   // from now on the user's own order
const isFav=x=>(AORG.fav||[]).includes(x.id);
function aTile(i){const x=APPL[i];return `<div class="atile${AEDIT?' aed':''}" style="--c:${x.color}" onclick="${AEDIT?'appOrg':'appInfo'}(${i})"><span class="aic">${ico(x)}</span><b>${esc(x.name)}</b>${AEDIT?`<span class="astar">${isFav(x)?'&#9733;':'&#9734;'}</span>`:''}${x.off?'<span class="sdt" title="Off: the master turns it on">off</span>':''}${!AEDIT&&(x.script||x.bt)?`<span class="sdt" title="${x.script?'Made by others, on the microSD':'Lives on the microSD: opens in about 20 s'}">SD</span>`:''}</div>`}
function drawApps(){const b=$('apb');if(!b)return;$('aorgb').classList.toggle('on',!!AEDIT);let h='';
 if(AQ.trim()){const q=fold(AQ.trim()).split(/\s+/),l=APPL.map((x,i)=>[x,i]).filter(([x])=>{const t=fold(x.name+' '+x.cat+' '+(x.desc||''));return q.every(w=>t.includes(w))})
   .sort((a,b)=>fold(b[0].name).includes(q[0])-fold(a[0].name).includes(q[0]));   // the name matching first
  b.innerHTML=l.length?`<div class="agrid" style="margin-top:12px">${l.map(a=>aTile(a[1])).join('')}</div>`:'<p class="note" style="margin-top:14px">No app matches.</p>';return}
 if(AEDIT)h+=`<p class="note" style="margin:10px 2px 0">Tap an app to make it a favourite or move it. Saved on this device.</p>`;
 const fav=(AORG.fav||[]).map(id=>APPL.findIndex(x=>x.id==id)).filter(i=>i>=0);
 if(fav.length)h+=`<div class="acat">&#9733; Favourites</div><div class="agrid">${fav.map(aTile).join('')}</div>`;
 aGroups().forEach((g,k,all)=>{if(!g.l.length&&!AEDIT)return;
  h+=`<div class="acat">${esc(g.n)}${AEDIT?`<span class="agb"><button onclick="gMove(${k},-1)" ${k?'':'disabled'} title="Up">&#9650;</button><button onclick="gMove(${k},1)" ${k<all.length-1?'':'disabled'} title="Down">&#9660;</button><button onclick="gRen(${k})" title="Rename">&#9998;</button><button onclick="gDel(${k})" title="Delete the group (its apps go back to their category)">&#128465;</button></span>`:''}</div>`+
   (g.l.length?`<div class="agrid">${g.l.map(aTile).join('')}</div>`:'<p class="note">Empty: move an app here.</p>')});
 if(AEDIT)h+=`<div class="btns"><button class="btn" onclick="gNew()">+ New group</button><button class="btn" onclick="orgReset()">Back to the categories</button><button class="btn pri" onclick="AEDIT=0;drawApps()">Done</button></div>`;
 b.innerHTML=h}
// one app: favourite, its group, its place in the group
function appOrg(i){const x=APPL[i],gs=aGroups(),k=gs.findIndex(g=>g.l.includes(i)),pos=gs[k].l.indexOf(i);
 openSheet(`<div class="ainfo"><span class="aic">${ico(x)}</span><h2 style="color:${x.color}">${esc(x.name)}</h2></div>
 <label class="prow"><span>&#9733; Favourite (at the top)</span><input type="checkbox" ${isFav(x)?'checked':''} onchange="favSet(${i},this.checked)"></label>
 <div class="field"><label>Group</label><select onchange="aMoveTo(${i},this.value)">${gs.map((g,j)=>`<option value="${j}" ${j==k?'selected':''}>${esc(g.n)}</option>`).join('')}</select></div>
 <div class="btns"><button class="btn" onclick="aShift(${i},-1)" ${pos?'':'disabled'}>&#9664; Earlier</button><button class="btn" onclick="aShift(${i},1)" ${pos<gs[k].l.length-1?'':'disabled'}>Later &#9654;</button></div>
 <div class="btns"><button class="btn pri" onclick="reApps()">Done</button></div>`)}
function reApps(){const e=AEDIT;openApps().then(()=>{AEDIT=e;drawApps()})}
function favSet(i,on){const id=APPL[i].id,f=(AORG.fav||[]).filter(x=>x!=id);if(on)f.push(id);AORG.fav=f;orgSave()}
function aMoveTo(i,k){orgFix();const id=APPL[i].id;AORG.groups.forEach(g=>g.a=g.a.filter(x=>x!=id));AORG.groups[+k].a.push(id);orgSave();appOrg(i)}
function aShift(i,d){orgFix();const id=APPL[i].id,g=AORG.groups.find(g=>g.a.includes(id)),p=g.a.indexOf(id),q=p+d;if(q<0||q>=g.a.length)return;
 [g.a[p],g.a[q]]=[g.a[q],g.a[p]];orgSave();appOrg(i)}
function gMove(k,d){orgFix();const g=AORG.groups,q=k+d;if(q<0||q>=g.length)return;[g[k],g[q]]=[g[q],g[k]];orgSave();drawApps()}
async function gRen(k){orgFix();const n=await ask('Rename the group','','Rename',0,AORG.groups[k].n);
 if(n&&n.trim()&&!AORG.groups.some((g,j)=>j!=k&&g.n==n.trim())){AORG.groups[k].n=n.trim().slice(0,30);orgSave()}reApps()}
async function gDel(k){orgFix();const g=AORG.groups[k];if(!await ask('Delete the group “'+g.n+'”?','Its apps go back to the group of their category.','Delete',1))return reApps();
 AORG.groups.splice(k,1);orgSave();orgFix();orgSave();reApps()}
async function gNew(){orgFix();const n=await ask('New group','A name, e.g. Every day','Create',0,'');
 if(n&&n.trim()&&!AORG.groups.some(g=>g.n==n.trim())){AORG.groups.unshift({n:n.trim().slice(0,30),a:[]});orgSave()}reApps()}
async function orgReset(){if(!await ask('Back to the categories?','The groups go back to the categories of the apps. The favourites stay.','Reset',1))return reApps();
 delete AORG.groups;orgSave();reApps()}
// an app's icon: its picture (script apps, app.json "icon": "icon.png") or its emoji
const ico=x=>x.img?`<img src="${esc(x.img)}" alt="">`:x.icon;
const permList=a=>a.perm&&a.perm.length?`<div class="perms"><b>This app can:</b><ul>${a.perm.map(p=>'<li>'+esc(p)+'</li>').join('')}</ul></div>`:'<div class="perms">This app asks for no special permission.</div>';
// the ESP Server is a part of the NAS, shown as an app: on/off, its boards, pairing
async function devSrv(){const r=await fetch('/api/devices');if(!r.ok)return toast(await r.text(),1);const j=await r.json();const a=DEVSRV;
 const live=j.devices.filter(d=>d.ago>=0&&d.ago<600).length;
 openSheet(`<div class="ainfo"><span class="aic">${a.icon}</span><h2 style="color:${a.color}">${a.name}</h2><p>${esc(a.desc)}</p>
 <div class="prow"><span><b>${j.on?'On':'Off'}</b><br><small class="mut">${j.on?`${j.devices.length} paired, ${live} active in the last 10 minutes`:'Boards can\'t pair or send anything'}</small></span>
 <button class="btn ${j.on?'':'pri'}" onclick="devOn(${j.on?0:1})">${j.on?'Turn off':'Turn on'}</button></div>
 <p class="note">It runs together with the NAS. For developers: the calls (HTTP and ESP-NOW) are in <b>docs/DEVICE_API.md</b> of the project, the Arduino library in <b>extras/NasLogger</b>.</p></div>
 <div class="btns"><button class="btn" onclick="openApps()">Back</button><button class="btn pri" style="flex:2" ${j.on?'':'disabled'} onclick="openSet('dev')">Pair and manage boards</button></div>`)}
async function featSet(id,v,i){const r=await fetch('/api/feat?id='+id+'&on='+v,{method:'POST'});toast(await r.text(),!r.ok);if(r.ok){APPL[i].off=!v;appInfo(i)}}
async function devOn(v){await post('/api/devices?op=on&v='+v);devSrv()}
async function btInstall(f){if(!f)return;toast('Copying '+f.name+' to the microSD...',0,1);const fd=new FormData();fd.append('f',f,f.name);
 const r=await fetch('/os/runtime',{method:'POST',body:fd}).catch(()=>null);toast(r?await r.text():'Board not reachable',!r||!r.ok);if(r&&r.ok)openApps()}
// the master's tools for the apps: what can be removed / where each one keeps its files
function appTool(t){const a=t=='un'?APPUN:APPDEV,l=APPL.map((x,i)=>[x,i]).filter(([x])=>t=='un'?x.script:x.dir);
 openSheet(`<div class="ainfo"><span class="aic">${a.icon}</span><h2 style="color:${a.color}">${a.name}</h2><p>${esc(a.desc)}</p></div>`+
 (l.map(([x,i])=>`<div class="prow"><span><b>${esc(x.name)}</b><br><small class="mut">${t=='un'?[x.ver?'version '+esc(x.ver):'',x.author?'by '+esc(x.author):''].filter(y=>y).join(' &middot; ')||'made by others':esc(x.dir)}</small></span>
  <button class="btn${t=='un'?' dan':''}" onclick="${t=='un'?`appRemove(${i})`:`appData(${i})`}">${t=='un'?'Remove':'Its files'}</button></div>`).join('')||`<p class="note">${t=='un'?'No apps made by others are installed.':'No app keeps files yet.'}</p>`)+
 `<div class="btns"><button class="btn" onclick="openApps()">Back</button></div>`)}
function appInfo(i){const a=APPL[i];if(a.server)return devSrv();if(a.inst)return instStart();if(a.un)return appTool('un');if(a.dev)return appTool('dev');
 if(a.usb)return openSheet(`<div class="ainfo"><span class="aic">${a.icon}</span><h2 style="color:${a.color}">${a.name}</h2><p>${esc(a.desc)}</p>
 <ol class="note" style="text-align:left;line-height:1.6"><li>On the computer, download the page below and save it.</li><li>Open the saved file with <b>Chrome</b> or <b>Edge</b> (double-click it, or drag it into the browser).</li>
 <li>Connect QuasiPC to the computer with a USB cable and press <b>Connect</b>.</li></ol>
 <p class="note">Browsers allow USB only to pages opened from a file or a secure https address, so this page can't run from QuasiPC's own address. Not on phones or iPhones; not in Firefox or Safari.</p></div>
 <div class="btns"><button class="btn" onclick="openApps()">Back</button><a class="btn pri" style="flex:2;text-align:center;text-decoration:none" href="/usb.html" download="QuasiPC-USB-Transfer.html">&#11015; Download the page</a></div>`);if(a.link)return openSheet(`<div class="ainfo"><span class="aic">${ico(a)}</span><h2 style="color:${a.color}">${esc(a.name)}</h2><p>${esc(a.desc)}</p>
 <p class="note">${a.off?'Off: apps not everybody uses start off, so the board keeps its memory for the rest.'+(ME.admin?'':' The master turns it on.'):'It runs together with the NAS: nothing stops while you play.'}</p></div><div class="btns"><button class="btn" onclick="openApps()">Back</button>${a.feat&&ME.admin&&!a.off?`<button class="btn" onclick="featSet('${a.feat}',0,${i})">Turn off</button>`:''}${a.off?(ME.admin?`<button class="btn pri" style="flex:2" onclick="featSet('${a.feat}',1,${i})">Turn on</button>`:''):`<button class="btn pri" style="flex:2" onclick="location.href='${a.link}'">&#9654; Open</button>`}</div>`);
 openSheet(`<div class="ainfo"><span class="aic">${ico(a)}</span><h2 style="color:${a.color}">${esc(a.name)}</h2><p>${esc(a.desc)}</p>
 ${a.script?`<p class="note">${[a.ver?'version '+esc(a.ver):'',a.author?'by '+esc(a.author):''].filter(x=>x).join(' &middot; ')}${a.ver||a.author?' &middot; ':''}made by others, kept on the microSD: it runs isolated and can only do what is listed below.</p>`+permList(a):''}
 ${a.miss?`<div class="warn"><b>Can't open on this board: ${esc(a.miss)}.</b></div>`:''}
 ${a.id=='blueradar'?`<p class="note">Blue Radar runs on QuasiOS-BT, the Bluetooth version of QuasiOS: it lives on the microSD (<b>/.sys/runtime/quasios-bt.bin</b>) and opening or closing it takes about 20 seconds.</p>`+(a.miss.includes('quasios-bt')&&ME.admin?`<label class="btn pri" style="display:block;text-align:center;margin-bottom:10px">Install quasios-bt.bin<input type="file" accept=".bin" class="hide" onchange="btInstall(this.files[0])"></label>`:''):''}
 <p class="note">While it runs the NAS and the network drive are off for everyone; closing the app brings them back${a.boot?`. This one restarts the board: the phone usually reconnects by itself in a few seconds; if it doesn't, connect it to ${ME.state==2?'your home Wi-Fi':'the Wi-Fi \u201c'+esc(ME.ap)+'\u201d'} again`:''}.</p></div>
 <div class="btns"><button class="btn" onclick="openApps()">Back</button>
 <button class="btn pri" style="flex:2" onclick="${a.script&&!a.ok?`appAllow(${i})`:`launch(${i})`}"${a.miss?' disabled':''}>&#9654; ${a.script&&!a.ok?'Allow and open':'Open'}</button></div>`)}
async function appAllow(i){const a=APPL[i];const r=await fetch('/os/apps/approve?id='+enc(a.id.slice(1)),{method:'POST'});if(!r.ok)return toast(await r.text(),1);a.ok=true;launch(i)}
function appRemove(i){const a=APPL[i];
 openSheet(`<h2>Remove ${esc(a.name)}?</h2><p class="note">The app goes away from the microSD.</p>
 <label class="chk" style="display:flex;gap:10px;align-items:center;margin:12px 0"><input type="checkbox" id="rmdata"> Delete its data too</label>
 <div class="btns"><button class="btn" onclick="appTool('un')">Cancel</button><button class="btn dan" onclick="appRemoveGo(${i})">Remove</button></div>`)}
async function appRemoveGo(i){const a=APPL[i];const r=await fetch(`/os/apps/remove?id=${enc(a.id.slice(1))}&data=${$('rmdata').checked?1:0}`,{method:'POST'});
 toast(await r.text(),!r.ok);if(r.ok){await openApps();appTool('un')}}
// ---- installing a script app: a folder with app.json and main.lua
const PERMW={'screen':"draw on the board's screen",'button':"use the board's button",'web':'have a page on your phone','storage':'keep its own files on the microSD','wifi-scan':'scan the Wi-Fi networks nearby','bluetooth':'use Bluetooth','pins':"use the board's free pins: buttons, sensors, motors, touch screens",'files':"read and change your files on the microSD from its page (not the system's, nor the Vault)",'lan':'wake the computers of your home network and see which devices are on','nas':'read the place of Weather and the symbols of BTC etc., and ask their prices (no keys or passwords)'};
let INST=null;
// The developer guide is not in the firmware: it is on GitHub, and this page saves a copy on the microSD
// (the phone downloads it: the board needs no internet for it).
const GUIDE_GH='https://github.com/Zapirio/QuasiOS/blob/main/docs/APP_DEVELOPMENT.txt',GUIDE_RAW='https://raw.githubusercontent.com/Zapirio/QuasiOS/main/docs/APP_DEVELOPMENT.txt',GUIDE_SD='/docs/app-development.txt';
async function guide(){const w=window.open('about:blank','_blank');
 const r=await fetch('/api/list?s=0&d=/docs').then(r=>r.ok&&r.json()).catch(()=>null),on=r&&r.ok&&r.files.some(f=>'/docs/'+f.n==GUIDE_SD);
 const u=on?'/raw?s=0&p='+enc(GUIDE_SD):GUIDE_GH;if(w)w.location=u;else location.href=u}
async function guideSave(){toast('Downloading the guide from GitHub...',0,1);
 try{const r=await fetch(GUIDE_RAW,{cache:'no-store'});if(!r.ok)throw 'GitHub answered '+r.status;const t=await r.blob();
  await fetch('/api/mkdir?s=0&p=/docs',{method:'POST'}).catch(()=>{});
  const fd=new FormData();fd.append('f',t,'app-development.txt');const u=await fetch('/api/upload?s=0&d=/docs',{method:'POST',body:fd});if(!u.ok)throw await u.text();
  toast('The guide is on the microSD: '+GUIDE_SD)}
 catch(e){toast(typeof e=='string'?e:'No internet on this device? The guide is also on GitHub',1)}}
const ARCH=/\.(zip|tar|tgz|tar\.gz)$/i;   // what the App Installer opens (on the phone): an app's package
function instStart(){const dir='webkitdirectory' in document.createElement('input')&&!/iPhone|iPad/.test(navigator.userAgent);
 openSheet(`<h2>App Installer</h2><p class="note">Apps made by others come as one file: <b>.zip</b> (or .tar, .tar.gz). Choose it, from this device or from the microSD, and the board does the rest.</p>
 <div class="inst"><button class="btn pri" onclick="$('instf').click()">&#128241; From this device</button>${SDOK?`<button class="btn pri" onclick="sdPick('/')">&#128190; From the microSD</button>`:''}
 ${dir?`<button class="btn" onclick="$('instd').click()">For developers: an app's folder</button>`:''}</div>
 <input type="file" id="instd" webkitdirectory multiple hidden onchange="instGot(this.files)"><input type="file" id="instf" accept=".zip,.tar,.tgz,.gz,application/zip,application/x-tar,application/gzip" hidden onchange="instGot(this.files)">
 <div class="btns"><button class="btn" onclick="openApps()">Back</button></div>`)}
let SDOK=true;   // (the microSD button: hidden once the card is found missing)
// the microSD, folders and app packages only
async function sdPick(d){const r=await fetch(`/api/list?s=0&d=${enc(d)}`).catch(()=>null);
 if(!r||!r.ok){toast(r?await r.text():'Board not reachable',1);if(r&&r.status==401)openLogin();return}
 const j=await r.json();if(!j.ok){SDOK=false;toast('No microSD card found',1);return instStart()}
 const l=j.files.filter(f=>f.d||ARCH.test(f.n)).sort((a,b)=>b.d-a.d||a.n.localeCompare(b.n)),up=d.replace(/\/[^/]+$/,'')||'/',pj=n=>(d=='/'?'':d)+'/'+n;
 SDL=l.map(f=>pj(f.n));
 openSheet(`<h2>From the microSD</h2><p class="note mono" style="word-break:break-all">${esc(d)}</p><div class="sdl">
 ${d!='/'?`<div class="sdr" onclick="sdPick('${esc(up).replace(/'/g,"\\'")}')"><b>&#8592;</b> Back</div>`:''}
 ${l.map((f,k)=>`<div class="sdr" onclick="${f.d?`sdPick(SDL[${k}])`:`sdGet(SDL[${k}],${f.s})`}">${f.d?'&#128193;':'&#128230;'} ${esc(f.n)}${f.d?'':`<small class="mut"> ${fmt(f.s)}</small>`}</div>`).join('')||'<p class="note">No folders or app packages (.zip, .tar, .tar.gz) here.</p>'}</div>
 <div class="btns"><button class="btn" onclick="instStart()">Back</button></div>`)}
let SDL=[];
async function sdGet(p,size){if(size>48<<20)return toast('Too big for an app (32 MB at most)',1);toast('Reading '+p.split('/').pop()+'...',0,1);
 try{const r=await fetch(`/dl?s=0&p=${enc(p)}`);if(!r.ok)throw await r.text();instGot([new File([await r.blob()],p.split('/').pop())])}catch(e){toast(String(e),1)}}
// A .zip is opened here, on the phone (the board only ever gets the plain files).
// Only "stored" and "deflate" entries, no encryption, no zip64: what every zip tool makes.
async function unzip(f){const b=new Uint8Array(await f.arrayBuffer()),v=new DataView(b.buffer),u32=o=>v.getUint32(o,true),u16=o=>v.getUint16(o,true);
 let e=-1;for(let i=b.length-22;i>=Math.max(0,b.length-65557);i--)if(u32(i)==0x06054b50){e=i;break}
 if(e<0)throw'this is not a .zip file';
 const n=u16(e+10),out=[];let o=u32(e+16),total=0;if(n>200)throw'too many files in the .zip';
 for(let k=0;k<n;k++){if(u32(o)!=0x02014b50)throw'the .zip is damaged';
  const flags=u16(o+8),meth=u16(o+10),csz=u32(o+20),usz=u32(o+24),nl=u16(o+28),xl=u16(o+30),cl=u16(o+32),lo=u32(o+42);
  const name=new TextDecoder().decode(b.subarray(o+46,o+46+nl));o+=46+nl+xl+cl;
  if(name.endsWith('/')||/(^|\/)(__MACOSX|\.)/.test(name))continue;
  if(flags&1)throw'the .zip is password-protected';if(usz>16777216)throw name+' is too big (max 16 MB)';if((total+=usz)>33554432)throw'the app is bigger than 32 MB';
  if(u32(lo)!=0x04034b50)throw'the .zip is damaged';const d=b.subarray(lo+30+u16(lo+26)+u16(lo+28),lo+30+u16(lo+26)+u16(lo+28)+csz);
  let data;if(meth==0)data=d;else if(meth==8){if(!window.DecompressionStream)throw"this browser can't open .zip files: update it, or choose the app's files";
   data=new Uint8Array(await new Response(new Blob([d]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer())}else throw'unsupported compression in the .zip';
  out.push({name,data})}
 return topFiles(out)}
// a single folder at the top (counter/app.json): take what is inside it
function topFiles(out){const tops=new Set(out.map(x=>x.name.includes('/')?x.name.split('/')[0]:''));const strip=tops.size==1&&!tops.has('')?[...tops][0].length+1:0;
 return out.map(x=>x.name.slice(strip)).map((nm,i)=>[nm,out[i].data]).filter(([nm])=>nm&&!nm.includes('/')).map(([nm,d])=>new File([d],nm))}
// a .tar, or a .tar.gz / .tgz (the browser unpacks the gzip): ustar, GNU long names, pax paths
async function untar(f){let b=new Uint8Array(await f.arrayBuffer());
 if(b[0]==0x1f&&b[1]==0x8b){if(!window.DecompressionStream)throw"this browser can't open .tar.gz files: update it, or use the .zip";
  b=new Uint8Array(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer())}
 const td=new TextDecoder(),str=(o,n)=>td.decode(b.subarray(o,o+n)).replace(/\0.*$/s,''),out=[];let o=0,total=0,longName='';
 while(o+512<=b.length&&b[o]){const size=parseInt(str(o+124,12).trim()||'0',8),type=String.fromCharCode(b[o+156]||48),body=o+512;
  if(str(o+257,5)!='ustar'&&!/^[0-7 ]+$/.test(str(o+124,12)))throw'this is not a .tar file';
  let name=longName||((str(o+345,155)?str(o+345,155)+'/':'')+str(o,100));longName='';
  if(type=='L')longName=str(body,size);
  else if(type=='x'){const m=/\d+ path=([^\n]*)\n/.exec(td.decode(b.subarray(body,body+size)));if(m)longName=m[1]}
  else if((type=='0'||type=='7')&&!/(^|\/)(__MACOSX|\.)/.test(name)){if(size>16777216)throw name+' is too big (max 16 MB)';if((total+=size)>33554432)throw'the app is bigger than 32 MB';
   out.push({name,data:b.slice(body,body+size)})}
  o=body+Math.ceil(size/512)*512}
 return topFiles(out)}
async function instGot(list){
 if(list.length==1&&/\.(zip|tar|tgz|gz)$/i.test(list[0].name)){try{list=await(/\.zip$/i.test(list[0].name)?unzip(list[0]):untar(list[0]))}catch(e){return toast(String(e),1)}}
 else if(list.length==1&&/\.(rar|7z|bz2|xz)$/i.test(list[0].name))return toast('This kind of archive can\'t be opened here: use a .zip (or .tar, .tar.gz)',1);
 // only the files at the top of the folder (its data/ folder, if any, is not part of the app)
 const fl=[...list].filter(f=>{const p=(f.webkitRelativePath||f.name).split('/');return p.length<=2&&/^[A-Za-z0-9._-]{1,48}$/.test(f.name)&&f.name[0]!='.'});
 const mf=fl.find(f=>f.name=='app.json');if(!mf)return toast('There is no app.json among these files',1);
 if(!fl.some(f=>f.name=='main.lua'))return toast('There is no main.lua among these files',1);
 let m;try{m=JSON.parse(await mf.text())}catch(e){return toast('app.json is not valid JSON: '+e.message,1)}
 if(typeof m.id!='string'||!/^[a-z0-9][a-z0-9-]{1,23}$/.test(m.id))return toast('The id in app.json must be 2-24 lowercase letters, digits and -',1);
 for(const [k,n] of [['name',24],['description',300],['author',40],['version',12],['category',20]]){const v=m[k]==null?'':m[k];   // as the board checks them
  if(typeof v!='string'||[...v].length>n||/[\x00-\x1f]/.test(v)||(k=='name'&&!v.trim()))return toast(`app.json: "${k}" must be text of at most ${n} characters, on one line`,1)}
 const size=fl.reduce((a,f)=>a+f.size,0);if(fl.length>64||size>33554432||fl.some(f=>f.size>16777216))return toast('An app can have at most 64 files, 16 MB each, 32 MB in all',1);
 const old=APPL.find(x=>x.id=='@'+m.id),perms=(Array.isArray(m.permissions)?m.permissions:[]).map(p=>PERMW[p]||('unknown: '+p));
 INST={m,fl};
 // its picture, if app.json names one: shown now, checked the same way as the board does
 let pic='',picNote='';const pn=typeof m.icon=='string'&&/^[A-Za-z0-9_-][A-Za-z0-9._-]{0,39}\.(png|jpe?g|webp)$/i.test(m.icon)?m.icon:'';
 if(pn){const pf=fl.find(f=>f.name==pn);if(!pf)picNote=pn+' is not among the files: the app will show &#129513;';
  else if(pf.size>32768)picNote=pn+' is bigger than 32 KB: the app will show &#129513;';
  else pic=`<span class="aic"><img src="${URL.createObjectURL(pf)}" alt=""></span>`}
 openSheet(`<div class="ainfo">${pic}<h2>${esc(String(m.name||m.id))}</h2>${picNote?`<p class="note" style="color:var(--red)">${picNote}</p>`:''}<p>${esc(String(m.description||''))}</p>
 <p class="note">${[m.version?'version '+esc(String(m.version)):'',m.author?'by '+esc(String(m.author)):''].filter(x=>x).join(' &middot; ')} &middot; ${fl.length} files, ${fmt(size)}${old?' &middot; <b>replaces the installed one</b> (its data stay)':''}</p>
 ${permList({perm:perms})}<p class="note">Install only apps from people you trust. It can't see your files, accounts or passwords, only what is listed above.</p></div>
 <div class="btns"><button class="btn" onclick="openApps()">Cancel</button><button class="btn pri" style="flex:2" id="instgo" onclick="instGo()">Install</button></div><div class="note" id="instp"></div>`)}
async function instGo(){const {m,fl}=INST;$('instgo').disabled=true;
 for(let i=0;i<fl.length;i++){const f=fl[i],q=`id=${enc(m.id)}&f=${enc(f.name)}&size=${f.size}${i?'':'&first=1&total='+fl.reduce((s,x)=>s+x.size,0)}`;$('instp').textContent=`Copying ${i+1} of ${fl.length}: ${f.name}`;
  const r=await fetch('/os/apps/put?'+q,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Args':q},body:f}).catch(()=>null);
  if(!r||!r.ok){$('instgo').disabled=false;return toast(r?await r.text():'Board not reachable',1)}}
 const r=await fetch('/os/apps/commit?id='+enc(m.id),{method:'POST'});toast(await r.text(),!r.ok);if(r.ok)openApps();else $('instgo').disabled=false}
function appData(i){const a=APPL[i];closeSheet();S=a.s;D=a.dir;load();goFiles()}
function launch(i){launchApp(APPL[i])}
async function launchApp(a){closeSheet();if(a.link){location.href=a.link;return}
 $('lname').textContent=a.name;$('lname').style.color=a.color;$('lmsg').textContent=a.bt?'It uses Bluetooth: copying QuasiOS-BT from the microSD and restarting, about 20 seconds...':a.boot?'Restarting the board... this page comes back by itself':'Starting...';$('launch').classList.remove('hide');   // at once: the board answers after reading the app
 const r=await fetch('/os/launch?id='+a.id,{method:'POST'}).catch(()=>null);if(!r||!r.ok){$('launch').classList.add('hide');return toast(r?await r.text():'Board not reachable',1)}
 if(a.boot)setTimeout(()=>{if(!$('launch').classList.contains('hide'))$('lmsg').innerHTML=esc($('lmsg').textContent)+'<br><br>'+esc(backHint({sta:ME.state==2,ap:ME.ap}))},15000);
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc==a.id?location.replace('/'):j.err?($('launch').classList.add('hide'),toast(a.name+' can\'t open: '+j.err,1)):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},a.boot?4000:1500)}

document.addEventListener('keydown',e=>{if(e.key=='Escape'){if(!$('back').classList.contains('hide'))closeSheet();else if(VP)closeV();else if(SELM)selMode(0)}
 else if(VP&&$('back').classList.contains('hide')&&(e.key=='ArrowLeft'||e.key=='ArrowRight')){e.preventDefault();vstep(e.key=='ArrowLeft'?-1:1);slideNext()}
 else if(VP&&e.key==' '&&$('back').classList.contains('hide')&&VG.length>1){e.preventDefault();slideToggle()}});
setGrid(GRID);
// "/?open=/folder": an app sends the user here (e.g. Image Compressor: its results)
me().then(()=>{S=ME.sd?0:1;const o=new URLSearchParams(location.search).get('open');
 if(o&&o[0]=='/'&&o.length<300&&!/(^|\/)\.\.(\/|$)/.test(o)){D=o.replace(/\/+$/,'')||'/';history.replaceState(null,'','/#files')}load();view()});
// a red dot on the Apps button when a QuasiPets pet needs something
function petAlert(){fetch('/api/pets/alert',{cache:'no-store'}).then(r=>r.json()).then(j=>$('appbtn').classList.toggle('alert',!!j.a)).catch(()=>{})}
petAlert();setInterval(petAlert,60000);
// the notifications of Q Automate (the action "notify"): shown once on this device
function autoAlert(){const s=+localStorage.getItem('qaSeen')||0;fetch('/api/auto/alerts?since='+s,{cache:'no-store'}).then(r=>r.ok?r.json():null).then(j=>{if(!j)return;
 j.items.slice(-3).forEach((n,i)=>setTimeout(()=>toast('\u2699\ufe0f '+n.text),i*3500));localStorage.setItem('qaSeen',j.seq<s?0:j.seq)}).catch(()=>{})}
autoAlert();setInterval(autoAlert,30000);
// the To Do items that are due (todo_rem.h): a card on top of the home; a tap opens To Do
function todoCard(){fetch('/api/todo',{cache:'no-store'}).then(r=>r.ok?r.json():null).then(j=>{const c=$('todoc');if(!j||!j.r.length){c.classList.add('hide');return}
 const w=x=>{const t=x.w.toLowerCase();return t[0].toUpperCase()+t.slice(1)};
 c.innerHTML='<h4>&#9989; To Do</h4>'+j.r.slice(0,6).map(x=>`<div class="tdr"><span>${esc(x.t)}</span><b class="${x.d<0?'late':x.d==0?'now':''}">${esc(w(x))}</b></div>`).join('')+(j.r.length>6?`<div class="tdr"><span class="mut">and ${j.r.length-6} more</span></div>`:'');
 c.classList.remove('hide')}).catch(()=>{})}
todoCard();setInterval(todoCard,60000);
</script></body></html>)HTML";
#include "gz/index_html.h"   // the same pages, gzip-compressed (tools/gzpages.py)
