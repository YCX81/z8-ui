// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const el = id => document.getElementById(id);
const capture = JSON.parse(el("capture").textContent);
const demo = Array.isArray(capture);
const packs = demo ? capture : [capture];
const canvas = el("screen"), ctx = canvas.getContext("2d");
const time = el("time"), row = el("row"), boxes = el("boxes");
const focusNames = ["AF-S", "AF-C", "MF"];
const choices = [["RAW","JPEG","RAW+J"],["Large","Medium","Small"],["Auto","Sun","Cloudy"],
                 focusNames,["Matrix","Spot"],["Off","On"],["sRGB","Adobe"]];
const indices = choices.map(() => 0);
const params = new URLSearchParams(location.search);
let zh = (params.get("lang") || navigator.language).startsWith("zh");
let pack = demo && params.get("theme") !== "h22" ? packs[1] : packs[0];
let page = pack.photo ? "photo" : "focus", cursor = pack.photo ? 3 : 0;
let timer = 0, photos, modes, tabs;

function tr(en, cn) { return zh ? cn : en; }
function nameOf(p) { return String.fromCharCode(...p.name); }
function labels() { return page === "photo" ? photos : modes; }
function value(i) {
    const en = choices[i][indices[i]];
    return tr(en, ({Large:"大", Medium:"中", Small:"小", Auto:"自动", Sun:"日光",
        Cloudy:"阴天", Matrix:"矩阵", Spot:"点测光", Off:"关闭", On:"开启"})[en] || en);
}
function translate() {
    document.documentElement.lang = zh ? "zh-CN" : "en";
    photos = tr(["Image quality","Image size","White balance","Focus mode","Metering","Silent mode","Color space"],
                ["图像品质","图像尺寸","白平衡","对焦模式","测光","静音模式","色空间"]);
    modes = tr(["AF-S  Single AF","AF-C  Continuous AF","MF  Manual focus"],["单次 AF","连续 AF","手动对焦"]);
    tabs = tr(["Playback","Photo","Video","Custom","Setup","Network","My menu"],
              ["回放","照片","视频","自定","设置","网络","我的菜单"]);
    const text = {
        title:tr("Menu simulator","菜单模拟器"), lang:tr("中文","English"),
        design:tr("Design","界面设计"), page:tr("Page","预览页面"),
        photo:tr("Photo","照片菜单"), focus:tr("Focus mode","对焦模式"),
        animation:tr("Entry animation","进场动画"), hits:tr("Hit regions","触摸区域"),
        resetLabel:tr("Reset","重置"), move:tr("Navigate","移动"), confirm:tr("Select","确认"),
        cancel:tr("Back","返回"),
        note:tr("Browser preview with sample settings and approximate fonts and icons. Changes stay in this tab.",
                "浏览器使用示例设置，字体和图标为近似效果。更改仅在当前页面有效。")
    };
    for (const [id,label] of Object.entries(text)) el(id).textContent = label;
    const controls = {up:tr("Previous row","上一行"),down:tr("Next row","下一行"),
        left:tr("Left","向左"),right:tr("Right","向右"),back:text.cancel,
        time:text.animation,speed:tr("Playback speed","播放速度"),row:tr("Selected row","选中行")};
    for (const [id,label] of Object.entries(controls)) el(id).setAttribute("aria-label",label);
}

// Resource keys match the sample model in preview.c. The card never supplies HTML.
function resource(k) {
    if (k === 500) return page === "photo" ? tr("Photo shooting menu","照片拍摄菜单") : el("focus").textContent;
    if (k === 501) return (cursor+1) + " / " + labels().length;
    if (k >= 200 && k < 207) return value(k-200);
    return photos[k-100] || modes[k-110] || tabs[k-520] ||
           ["▷","◎","▹","☷","⚙︎","⌁","☆"][k-540] ||
           ["◇","▣","☀︎","◎","⊕","♪","◈"][k-300] ||
           ({509:"‹",510:"›",511:"✓"})[k] || "·";
}
function drawCommand([kind,x,y,w,h,rgb,key,size,align]) {
    ctx.fillStyle = "#" + rgb.toString(16).padStart(6,"0");
    ctx.beginPath();
    if (kind === 1) {
        if (size && ctx.roundRect) ctx.roundRect(x,y,w,h,size);
        else ctx.rect(x,y,w,h);
        ctx.fill();
        return;
    }
    ctx.save();
    ctx.rect(x,y,w,h);
    ctx.clip();
    ctx.font = (size || h) + "px system-ui, sans-serif";
    ctx.textAlign = ["left","center","right"][align];
    ctx.textBaseline = "middle";
    ctx.fillText(resource(key),x+w*align/2,y+h/2,w);
    ctx.restore();
}
function samples() {
    if (demo && page === "focus" && indices[3]) return pack["focus"+indices[3]][cursor];
    return pack[page][cursor];
}
function frame() { return samples()[Number(time.value)]; }
function draw() {
    const f = frame();
    ctx.clearRect(0,0,720,480);
    f.commands.forEach(drawCommand);
    if (boxes.checked) {
        ctx.strokeStyle = "#f03c82";
        ctx.lineWidth = 2;
        for (const [,x,y,w,h] of f.hits) ctx.strokeRect(x+1,y+1,w-2,h-2);
    }
    const ms = +time.max ? Math.floor(pack.duration*time.value/time.max) : 0;
    el("statsTime").textContent = ms+" / "+pack.duration+" ms";
    el("stats").textContent = f.commands.length+tr(" draws"," 条绘制命令")+" · "+f.hits.length+tr(" hits"," 个触摸区域");
}
function update() {
    cancelAnimationFrame(timer);
    const name = nameOf(pack);
    el("name").textContent = name;
    el("code").textContent = "UI"+String(pack.id).padStart(2,"0");
    for (const theme of ["h22","slate"]) el(theme).setAttribute("aria-pressed",name.toLowerCase() === theme);
    for (const key of ["photo","focus"]) {
        el(key).hidden = !pack[key];
        el(key).setAttribute("aria-pressed",key === page);
    }
    row.replaceChildren(...labels().map((label,i) => new Option(label,i)));
    row.value = cursor;
    const selected = labels()[cursor];
    canvas.setAttribute("aria-label",name+" · "+el(page).textContent+" · "+selected);
    el("status").textContent = page === "focus"
        ? selected + tr(" highlighted · "," 已高亮 · ") + value(3) + tr(" selected"," 已生效")
        : demo && cursor === 3 ? tr("Press OK or tap Focus mode to open it.","按 OK 或点按「对焦模式」进入子菜单。")
        : selected + " · " + value(cursor);
    const shortcut = demo && page === "photo";
    el("playLabel").textContent = shortcut ? tr("Play focus animation","播放对焦页动画") : tr("Replay","重播");
    time.max = (shortcut ? pack.focus[0] : samples()).length-1;
    time.value = shortcut ? 0 : time.max;
    el("play").disabled = time.disabled = el("speed").disabled = !+time.max;
    draw();
}
function replay() {
    if (demo && page === "photo") openFocus(false);
    cancelAnimationFrame(timer);
    const start = performance.now(), duration = pack.duration / +el("speed").value;
    function sample(now) {
        time.value = Math.round(time.max * Math.min(1,(now-start)/duration));
        draw();
        if (time.value !== time.max) timer = requestAnimationFrame(sample);
    }
    if (duration) sample(start);
}
function openFocus(animate = true) {
    if (!pack.focus) return;
    page = "focus";
    cursor = indices[3];
    update();
    if (animate && !matchMedia("(prefers-reduced-motion: reduce)").matches) replay();
}
function back() {
    if (!pack.photo) return;
    page = "photo";
    cursor = 3;
    update();
}
function move(step) {
    const count = labels().length;
    cursor = (cursor+count+step)%count;
    update();
}
function activate() {
    if (!demo) { update(); return; }
    if (page === "focus") {
        indices[3] = cursor;
        back();
    } else if (cursor === 3) openFocus();
    else {
        indices[cursor] = (indices[cursor]+1)%choices[cursor].length;
        update();
    }
}
function chooseTheme(next) {
    pack = next;
    update();
    if (page === "focus" && !matchMedia("(prefers-reduced-motion: reduce)").matches) replay();
}
el("themes").hidden = !demo;
el("name").hidden = demo;
row.hidden = demo;
el("stats").hidden = demo;
el("h22").onclick = () => chooseTheme(packs[0]);
el("slate").onclick = () => chooseTheme(packs[1]);
el("lang").onclick = () => { zh = !zh; translate(); update(); };
el("photo").onclick = el("menu").onclick = el("back").onclick = back;
el("focus").onclick = () => openFocus();
el("up").onclick = () => move(-1);
el("down").onclick = () => move(1);
el("left").onclick = () => page === "focus" ? back() : move(-1);
el("right").onclick = el("ok").onclick = activate;
el("reset").onclick = () => {
    indices.fill(0);
    boxes.checked = false;
    el("speed").value = "1";
    if (pack.photo) back(); else openFocus(false);
};
el("play").onclick = replay;
row.onchange = () => { cursor = +row.value; update(); };
boxes.onchange = draw;
time.oninput = () => {
    const position = time.value;
    if (demo && page === "photo") openFocus(false);
    cancelAnimationFrame(timer);
    time.value = position;
    draw();
};
canvas.onclick = event => {
    const r = canvas.getBoundingClientRect();
    const x = (event.clientX-r.left)*720/r.width, y = (event.clientY-r.top)*480/r.height;
    for (const [id,l,t,w,h] of frame().hits.slice().reverse()) {
        if (x < l || y < t || x >= l+w || y >= t+h) continue;
        if (id === 0xf001) return back();
        if (id >= 0xf010) {
            el("status").textContent = tr("This sample covers Photo and Focus mode.","示例仅包含照片菜单和对焦模式页。");
            return;
        }
        if (id >= 1 && id <= labels().length) {
            cursor = id-1;
            activate();
        }
        return;
    }
};
const keys = {ArrowUp:"up",ArrowDown:"down",ArrowLeft:"left",ArrowRight:"right",Enter:"ok",Escape:"back"};
document.addEventListener("keydown", event => {
    if (event.altKey || event.ctrlKey || event.metaKey || !Object.hasOwn(keys,event.key)) return;
    if (event.target.matches("select,input,a") || (event.key === "Enter" && event.target.matches("button"))) return;
    event.preventDefault();
    el(keys[event.key]).click();
    canvas.focus({preventScroll:true});
});
ctx.scale(2,2);
translate();
update();
