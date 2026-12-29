#!/usr/bin/env python3
"""Join an explicit inventory to the complete visual suite; never infer a pass from SSIM alone."""
import hashlib
import json
from pathlib import Path
from collections import Counter,defaultdict
root=Path(__file__).resolve().parents[2]
visual=root/'tests/visual/current'
docs=root/'docs'
results=json.loads((visual/'report/summary.json').read_text())['cases']
native=root/'reference/screenshots'
by_id=defaultdict(list)
def read(p): return json.loads(p.read_text())
for png in sorted(native.rglob('*.png')):
    key=png.relative_to(native).with_suffix('').as_posix()
    ref=read(png.with_suffix('.json'))
    case=results[key]
    if 'ssim' in case:
        metrics=read(visual/'report'/key/'metrics.json')
        for name,p in [('reference',png),('candidate',visual/'vulkan'/(key+'.png'))]:
            if (metrics[name]['sha256']!=hashlib.sha256(p.read_bytes()).hexdigest()
               or metrics[name]['metadata']!=read(p.with_suffix('.json'))):
                raise ValueError(f'{key} {name} changed. Regenerate captures.')
        if metrics['status']!=case['status']: raise ValueError(key)
    by_id[ref['component']].append(key)
    if 'frontFrame' in ref: by_id['overlap'].append(key)
items=[]
def add(category,implementation,components,notes=''):
    for name,sources in components.items():
        keys=sorted({k for src in sources.split() for k in by_id[src]})
        passes=[k for k in keys if results[k]['passed']]
        status='Implemented, validation pending' if keys else 'Implemented, reference unavailable'
        if not implementation: status='Not implemented'
        if keys and len(passes)==len(keys): status='Validated within tolerance'
        if keys and all(results[k].get('changed_pixels')==0 and results[k]['passed'] for k in keys):
            status='Pixel-identical under specified conditions'
        items.append(dict(component=name,category=category,api=implementation,status=status,
                          static_cases=keys,passed=passes,limits=notes))
def group(category,api,names,notes=''):
    add(category,api,{n:'' for n in names.split('|')},notes)
add('Buttons','Context::button',{'Push button':'button swiftButton','Prominent button':'prominent','Default action':'prominent','Destructive button':'destructive','Borderless button':'borderless','Icon button':'icon','Circular button':'circular','Help button':'help'},'Render style only. Default keyboard routing belongs to the caller.')
add('Buttons','Context::button + caller state',{'Toggle button':'toggleButton'})
group('Buttons','Context::button','Secondary button','Uses the standard face.')
add('Controls','check',{'Checkbox':'checkbox','Mixed checkbox':'mixed','Radio button':'radio'})
add('Controls','Context::toggle',{'Switch':'toggle swiftToggle'},'See the separate motion and tracking reports.')
for api,sample,name in [('slider','slider','Slider'),('stepper','stepper','Stepper'),('segments','segmented','Segmented control'),('disclosure','disclosure','Disclosure'),('progress','progress','Progress bar'),('spinner','spinner','Activity indicator'),('level','level','Level indicator')]:
    add('Controls',api,{name:sample})
for item in items:
    if item['component'] in ('Slider','Switch'):
        item.update(tracking_report='tests/visual/thumb/summary.json',
                    tracking_status='Implemented, validation pending',
                    tracking_limits='Regular 1x pink in light and dark. Maximum edge distance exceeds 1 px.')
add('Input','field',{'Text field':'text','Secure field':'secure','Search field':'search','Multiline editor':'editor','Numeric input':'numeric'},'Code-point editing. Complex shaping and candidate windows need platform tests.')
group('Input','field','Selection highlight|Caret|Placeholder|Focus ring|Disabled state','Rendered as part of field fixtures. No isolated validation.')
group('Input','field + Context::outline','Validation feedback','Application supplies the validation rule.')
for api,sample,name in [('combo','combo','Combo box'),('datePicker','date','Date picker'),('timePicker','time','Time picker'),('colorPicker','color','Color picker')]:
    add('Input',api,{name:sample},'English labels. Test scope is closed state.')
add('Menus','Context::menu',{'Pop-up button':'menu'},'Closed button only.')
add('Menus','commands',{'Pull-down menu':'pulldown'},'Closed button only.')
group('Menus','commands','Dropdown menu|Context menu|Nested submenu|Menu separator|Keyboard shortcut label|Checked menu item|Selected menu item','Click-driven. Native open states remain unmeasured.')
add('Surfaces','Context::popover',{'Popover':'popover'},'Content plate and arrow. No automatic anchor placement.')
group('Surfaces','tooltip','Tooltip')
group('Surfaces','notice','Notification')
for name in ('Alert', 'Modal dialog', 'Sheet', 'Confirmation', 'Information dialog', 'Floating panel', 'Modal backdrop'):
    group('Surfaces','dialog',name,'In-canvas presentations. No native focus or transition validation.')
    if name in ('Alert', 'Modal dialog', 'Confirmation', 'Modal backdrop'):
        items[-1].update(status='Implemented, validation pending',
                         reference='reference/measurements/dialog',
                         reports=['tests/visual/dialog/metrics.json', 'tests/visual/dialog/motion.json'],
                         interaction_test='tests/interaction/controls.cpp',
                         limits='25F84 confirmation layout and motion at 1×. Light motion calibrated on one chart. Edge and focus validation pending.')
group('Surfaces',None,'Command palette','No native reference identified for the selected release.')
group('Windows','window.hpp','Window chrome|Traffic lights|Title bar|Toolbar|Toolbar button|Menu bar|Navigation controls|Resize handle|File selection','In-canvas window and file model. OS integration and open menu behavior unvalidated.')
for item in items:
    if item['component'] == 'Navigation controls':
        item.update(api='navigation + toolbarButton',status='Implemented, validation pending',
                    limits='Dark crop geometry only. Native scale, light state and motion unverified.',
                    evidence='docs/evidence.md', interaction_test='tests/interaction/navigation.cpp')
group('Navigation','Sidebar::layout + Sidebar::draw + sidebarItem','Sidebar',
      'Native 25F84 endpoints and edge trajectories available. Layout replay misses tolerance. No matching full-window pixel score.')
items[-1].update(status='Implemented, validation pending', reference='reference/measurements/sidebar/analysis.json',
                 trajectory='tests/animation/sidebar.json')
group('Navigation','divider + scroll','Split view|Scroll view|Overlay scrollbar|Inspector panel','Caller composes the panes. No native accessibility bridge.')
group('Navigation','tabs','Tab bar|Tab view|Breadcrumb|Path control','Selection API. Caller renders selected content.')
group('Data','table','List|Table|Outline|Tree|Row selection|Drag and drop indicator|Empty state','Two-column rows. Flat reorder only.')
group('Data','collection','Collection view')
add('Data','groupBox',{'Group box':'group'})
add('Data','Context::text',{'Label':'label'})
add('Data','separator',{'Separator':'separator'})
group('Data','Context::text','Section header')
group('Data','badge','Badge')
group('Materials','Theme + Context::fill','Standard background','Flat surface tokens. Other system materials need evidence.')
add('Materials','Context::glass',{'Liquid Glass':'glass swiftGlass'},'Stationary plates at 1×. Overlap and photo probes use inactive windows. Several optical probes used for calibration.')
group('Materials','Context::glass','Translucency|Glass surface|Tinted glass|Interactive glass|Floating glass container|Glass merging and separation|Shape morphing','Experimental parameters. Dynamic effects lack paired native trajectories.')
add('Materials','Context::glass',{'Overlapping glass':'overlap'},'Two stationary sibling surfaces in inactive windows.')
group('Materials',None,'Vibrancy','Requires content-dependent native observations.')
group('Materials','scroll + ScrollHeader','Scroll edge effects','Top detail toolbar only. AppKit soft edge chart at 1× in both appearances. High-frequency edge errors remain.')
items[-1].update(status='Implemented, validation pending',
                 reference='reference/measurements/scroll-edge',
                 reports=['tests/visual/scroll-edge/metrics.json'],
                 interaction_test='tests/interaction/scroll_edge.cpp')
group('Animation','Spring','Spring integration|Interruptible motion|Reduce Motion','Solver correctness does not establish native equivalence.')
group('Animation',None,'Elastic overscroll','Awaiting native trajectories.')
group('Animation','dialog','Sheet transition','Uses the confirmation curve. No dedicated sheet trajectory.')
group('Animation',None,'Menu expansion and dismissal|Animated popover presentation|Native window resizing dynamics','Awaiting native trajectories.')
group('Media','videoControls + Player','Video player',
      'WebKit calibration only. Transfer, press responses, playback menu and timing remain provisional.')
items[-1].update(status='Implemented, validation pending',
                 reference='reference/measurements/player/webkit/856',
                 reports=['tests/visual/player/'+s+'/metrics.json' for s in ('poster','paused','playing')],
                 interaction_test='tests/interaction/player.cpp')
group('Other',None,'Token field|Path picker|Rating indicator|Color panel|Font panel|Touch Bar|Sharing service picker','Additional catalogue items outside the current measured set.')
covered={k for item in items for k in item['static_cases']}
if covered!=set(results):raise ValueError(set(results)-covered)
manifest=dict(target='macOS 26.5.2 (25F84)',scope='Static statuses apply only to the listed pairs. Provisional APIs are not proof of complete native behavior.',
              results='tests/visual/current/report/summary.json',summary=Counter(i['status'] for i in items),components=items)
(docs/'component-coverage.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print(len(items),manifest['summary'])
