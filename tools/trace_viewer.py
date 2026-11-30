#!/usr/bin/env python3
"""Render BBTRACE JSONL captured from the kernel serial console as one HTML file."""

import argparse
import html
import json
import re
from pathlib import Path


def read_events(path: Path, session_id: int | None) -> list[dict]:
    events = []
    expected_counts: dict[int, int] = {}
    for line_number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        header = re.search(r"trace export session=(\d+) events=(\d+)", line)
        if header:
            expected_counts[int(header.group(1))] = int(header.group(2))
        marker = "BBTRACE "
        position = line.find(marker)
        if position < 0:
            continue
        try:
            event = json.loads(line[position + len(marker):])
        except json.JSONDecodeError as error:
            raise SystemExit(f"{path}:{line_number}: invalid BBTRACE JSON: {error}") from error
        if session_id is None or event.get("session") == session_id:
            events.append(event)
    if not events:
        suffix = f" for session {session_id}" if session_id is not None else ""
        raise SystemExit(f"no BBTRACE events found{suffix} in {path}")
    observed: dict[int, int] = {}
    for event in events:
        sid = int(event.get("session", 0))
        observed[sid] = observed.get(sid, 0) + 1
    for sid, count in observed.items():
        expected = expected_counts.get(sid)
        if expected is not None and count != expected:
            raise SystemExit(f"incomplete serial export for session {sid}: got {count}/{expected} events")
    return events


def render(events: list[dict], source: Path) -> str:
    payload = json.dumps(events, separators=(",", ":")).replace("</", "<\\/")
    kinds = sorted({event.get("type", "unknown") for event in events})
    options = "".join(f'<option value="{html.escape(kind, quote=True)}">{html.escape(kind)}</option>' for kind in kinds)
    title = f"BB trace session {events[0].get('session', '?')}"
    return f'''<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)}</title>
<style>
:root {{ color-scheme: dark; font: 15px/1.45 system-ui, sans-serif; background:#0a1020; color:#e7edf8; }}
body {{ margin:0; }} header {{ padding:24px 4vw 14px; background:linear-gradient(110deg,#101b35,#152b38); border-bottom:1px solid #2c3c59; }}
h1 {{ margin:0 0 6px; font-size:24px; }} .sub {{ color:#aebbd1; }} main {{ padding:20px 4vw 40px; }}
.toolbar {{ display:flex; gap:16px; align-items:center; flex-wrap:wrap; margin-bottom:14px; color:#c8d3e5; }}
select {{ background:#111b2e; border:1px solid #40516d; color:#fff; padding:7px 10px; border-radius:7px; }}
.chart {{ overflow:auto; border:1px solid #293850; border-radius:12px; background:#0d1525; }}
svg {{ display:block; min-width:900px; }} .lane {{ stroke:#26354d; stroke-width:1; }} .lane-label {{ fill:#bdc9dc; font-size:13px; }}
.tick-label {{ fill:#7f91ac; font-size:11px; }} .causal {{ stroke:#9db6db; stroke-width:1.3; opacity:.5; marker-end:url(#arrow); }}
.event {{ stroke:#07101e; stroke-width:2; cursor:pointer; }} .event:hover {{ stroke:#fff; stroke-width:3; }}
.panel {{ margin-top:14px; padding:14px 16px; min-height:70px; border:1px solid #293850; border-radius:10px; background:#0d1525; }}
code {{ color:#9de1ce; }} .hint {{ color:#91a2bb; font-size:13px; }}
</style>
<header><h1>{html.escape(title)}</h1><div class="sub">{len(events)} events · ticks {events[0].get('tick', 0)}–{events[-1].get('tick', 0)} · source: {html.escape(source.name)}</div></header>
<main><div class="toolbar"><label>Show events <select id="filter"><option value="all">all types</option>{options}</select></label><span id="summary"></span></div>
<div class="chart"><svg id="timeline" role="img" aria-label="Kernel event timeline"></svg></div>
<div class="panel" id="details"><span class="hint">Click an event to inspect its source, task, tick, payload, and causal parent.</span></div>
<p class="hint">Each circle is a recorded kernel event. Lines point from a cause event to its dependent event. Horizontal position follows trace order; the tooltip shows the PIT tick.</p></main>
<script>
const events = {payload};
const colors = {{irq:'#f3a64a',keyboard:'#ff7b72',scheduler:'#79a9ff',shell:'#c3a6ff','page-fault':'#ff5570',workload:'#55d6be',network:'#60d394',power:'#f4d35e',unknown:'#9ba9bd'}};
const pids = [...new Set(events.map(e => e.pid))].sort((a,b) => a-b);
const W = Math.max(1000, events.length * 34 + 220), left = 160, right = W - 36, rowH = 76, top = 52;
const H = top + pids.length * rowH + 28, svg = document.getElementById('timeline');
svg.setAttribute('viewBox', `0 0 ${{W}} ${{H}}`); svg.setAttribute('width', W); svg.setAttribute('height', H);
const NS='http://www.w3.org/2000/svg'; const el=(tag,attrs={{}})=>{{const n=document.createElementNS(NS,tag);for(const [k,v] of Object.entries(attrs))n.setAttribute(k,v);return n;}};
const idMap=new Map(events.map((e,i)=>[String(e.event_id),i])); const positions=[];
pids.forEach((pid,row)=>{{const y=top+row*rowH;const label=el('text',{{x:14,y:y+5,class:'lane-label'}});label.textContent=`PID ${{pid}}`;svg.append(label);svg.append(el('line',{{x1:left,y1:y+rowH/2,x2:right,y2:y+rowH/2,class:'lane'}}));}});
events.forEach((e,i)=>{{const x=left+(events.length<2?0:i*(right-left)/(events.length-1));const row=Math.max(0,pids.indexOf(e.pid));const y=top+row*rowH+rowH/2;positions.push({{x,y}});if(e.cause && idMap.has(String(e.cause))){{const parent=positions[idMap.get(String(e.cause))];if(parent)svg.append(el('line',{{x1:parent.x,y1:parent.y,x2:x,y2:y,class:'causal','data-type':e.type}}));}}}});
events.forEach((e,i)=>{{const p=positions[i],dot=el('circle',{{cx:p.x,cy:p.y,r:9,fill:colors[e.type]||colors.unknown,class:'event','data-type':e.type,'data-index':i}});const title=el('title');title.textContent=`#${{e.event_id}} ${{e.type}} · tick ${{e.tick}} · pid ${{e.pid}} · cause ${{e.cause||'none'}}`;dot.append(title);dot.addEventListener('click',()=>{{document.getElementById('details').innerHTML=`<b>${{e.type}}</b> · event <code>${{e.event_id}}</code> · tick <code>${{e.tick}}</code> · PID <code>${{e.pid}}</code><br>Cause event: <code>${{e.cause||'none'}}</code> · data: <code>${{e.data0}}</code>, <code>${{e.data1}}</code>`;}});svg.append(dot);}});
const filter=document.getElementById('filter');filter.addEventListener('change',()=>{{const value=filter.value;svg.querySelectorAll('.event,.causal').forEach(n=>n.style.display=value==='all'||n.dataset.type===value?'':'none');}});
document.getElementById('summary').textContent=`${{pids.length}} task lane(s) · ${{new Set(events.map(e=>e.type)).size}} event type(s)`;
</script></html>'''


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial_log", type=Path, help="QEMU serial capture containing BBTRACE rows")
    parser.add_argument("output_html", type=Path, help="standalone HTML file to write")
    parser.add_argument("--session", type=int, help="select one trace session from the capture")
    args = parser.parse_args()
    events = read_events(args.serial_log, args.session)
    args.output_html.write_text(render(events, args.serial_log), encoding="utf-8")
    print(f"wrote {len(events)} events to {args.output_html}")


if __name__ == "__main__":
    main()
