// Software-level smoke test of generated inspector selection and rendering logic.
// A tiny DOM/canvas stub is intentionally not a browser render test.
import fs from "node:fs";
import vm from "node:vm";
import assert from "node:assert/strict";

const html = fs.readFileSync(process.argv[2], "utf8");
const script = html.split("<script>")[1].split("</script>")[0];
const context2d = new Proxy({}, { get: () => () => {}, set: () => true });
class Element {
    constructor() { this.children = []; this.value = ""; this.textContent = ""; this.checked = true; }
    append(...items) {
        this.children.push(...items);
        if (this.children.length === items.length && items[0]?.value) this.value = items[0].value;
    }
    replaceChildren() { this.children = []; this.value = ""; }
    addEventListener() {}
    getContext() { return context2d; }
    style = {};
}
class MockImage {
    set src(value) { assert(value.startsWith("data:image/png;base64,")); queueMicrotask(() => this.onload()); }
}
const elements = new Map();
const document = {
    getElementById: id => {
        if (!elements.has(id)) elements.set(id,new Element());
        return elements.get(id);
    },
    createElement: () => new Element()
};
for(const [id,value] of [["side","a"],["condition","repeat"]])document.getElementById(id).value=value;
const ctx=vm.createContext({document,Image:MockImage,queueMicrotask,console});
vm.runInContext(script,ctx);
const tested=await vm.runInContext(`
(async()=>{
 let n=0;
 for(const [condition,rows] of Object.entries(DATA.rows)){
    $("condition").value=condition;configure();
    for(const r of rows){
        $("pair").value=r.pair;$("side").value=r.query_side;$("trial").value=r.trial;$("method").value=r.method;
        await render();
        if($("verdict").textContent!==(r.joint_success==="1"?"Joint pose correct":"Joint pose incorrect"))throw Error("Wrong case verdict");
        if($("query").width!==(condition.startsWith("hybrid_")||condition.startsWith("frame_")?96:48))throw Error("Wrong patch size");
        if($("metrics").children.length!==(condition.startsWith("frame_")?6:condition.startsWith("hybrid_")?7:4))throw Error("Missing method metrics");
        n++;
    }
 }
 return n;
})()
`,ctx);
assert(tested>0);
console.log("Inspector selection checks:",tested);
