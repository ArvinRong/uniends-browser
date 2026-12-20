// Run the browser's isolated editor function against a minimal input model.
const fs = require("node:fs");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const path = require("node:path");
const probe = fs.readFileSync(path.resolve(__dirname, "../src/bb10-wpe-browser-probe.c"), "utf8");
const body = probe.split("static const char pad_editor_script[] =")[1].split(/\r?\n    ;/)[0]
    .trim().split(/\r?\n/).map(line => JSON.parse(line.trim())).join("");
const document = {};
const edit = vm.runInNewContext("(" + body + ")", {document});
function field(value, start) {
    const n = document.activeElement = {
        value, tagName:"TEXTAREA",
        blur() { document.activeElement=null; },
        setSelectionRange(a,b,dir) {
            this.selectionStart=a;
            this.selectionEnd=b;
            this.selectionDirection=dir;
        }
    };
    n.setSelectionRange(start,start,"none");
    return n;
}
const range = n => [n.selectionStart,n.selectionEnd,n.selectionDirection];
const [inspect,left,right,up,down,anchor,finish] = [0,1,2,3,4,5,6];
const n=field("a汉🙂de\n123",2);
assert.equal(edit(inspect,1),1);
assert.equal(edit(right,1),1);
assert.equal(n.selectionStart,4);
assert.equal(edit(anchor,1),2);
assert.equal(edit(left,2),3);
assert.deepEqual(range(n),[1,4,"backward"]);
assert.equal(edit(right,3),3);
assert.deepEqual(range(n),[4,5,"forward"]);
assert.equal(edit(finish,1),4);
assert.equal(edit(down,1),1);
assert.equal(n.selectionStart,6);
assert.equal(edit(down,1),0);
assert.equal(document.activeElement,null);
const t=field("a\nbc",3);
assert.equal(edit(up,1),1);
assert.equal(t.selectionStart,2);
assert.equal(edit(up,1),0);
assert.equal(document.activeElement,null);
const single=field("123",2);
single.tagName="INPUT";
single.type="search";
assert.equal(edit(right,6),1);
assert.equal(single.selectionStart,3);
assert.equal(edit(right,1),0);
const secret=field("",0);
secret.tagName="INPUT";
secret.type="password";
Object.defineProperty(secret,"value",{get(){throw Error("unexpected value read");}});
assert.equal(edit(left,1),0);
console.log("PASS pad editor: graphemes, anchor crossing, paragraphs, edge blur, sensitive input");

// Use the same snapshot string consumed by installField in the native WebView.
const strings=probe.split("void bb10_research_browser_probe_fcc_snapshot(")[1]
    .split("char* script=g_strdup_printf(")[1].split(",x,width,y,height,serial);")[0];
const snapshotScript=strings.trim().split(/\r?\n/).map(s=>s.trim())
    .filter(s=>s.startsWith('"')).map(s=>JSON.parse(s)).join("");
function snapshot(width, privateField, inputMode="text") {
    const control=field("typed",3);
    Object.assign(control,{
        tagName:"INPUT",type:"text",inputMode,
        closest(selector) {return selector.includes("spellcheck") && privateField ? this : null;},
        getBoundingClientRect() {return {left:10,top:10,right:250,bottom:50,width:240,height:40};}
    });
    document.elementFromPoint=()=>control;
    document.querySelectorAll=()=>[control];
    document.documentElement={appendChild(){}};
    document.createElement=()=>({style:{},remove(){},scrollWidth:30});
    const args=[30,720,30,720,1];
    return vm.runInNewContext(snapshotScript.replace(/%[du]/g,()=>args.shift()),{
        document,visualViewport:{width,height:width},getComputedStyle:()=>({})
    }).split("|");
}
for(const width of [600,1280]){
    const normal=snapshot(width,false);
    assert.equal(normal.length,42);
    assert.equal(normal[6],String(width));
    assert.equal(normal[41],"1");
    assert.equal(snapshot(width,true)[41],"0");
    assert.equal(snapshot(width,false,"numeric")[41],"0");
}
console.log("PASS native editor snapshot: mobile, desktop, prediction flags");
