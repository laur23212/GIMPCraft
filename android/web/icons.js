/* icons.js — One line drawing for every tool, chosen by its name.
 *
 * exports: D (paths in 24 x 24), icon()
 * used_by: app.js, sheets.js
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
const D = {
  adjust: 'M8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0M12 3v2M12 19v2M3 12h2M19 12h2M5.6 5.6l1.4 1.4M17 17l1.4 1.4M5.6 18.4L7 17M17 7l1.4-1.4',
  looks: 'M12 3l2.2 6.8L21 12l-6.8 2.2L12 21l-2.2-6.8L3 12l6.8-2.2z',
  cutout: 'M4 8V5a1 1 0 0 1 1-1h3M16 4h3a1 1 0 0 1 1 1v3M20 16v3a1 1 0 0 1-1 1h-3M8 20H5a1 1 0 0 1-1-1v-3M9 10a3 3 0 1 0 6 0a3 3 0 1 0-6 0M7.5 17c.6-2.4 2.2-3.5 4.5-3.5s3.9 1.1 4.5 3.5',
  stick: 'M4 5h16v11H11l-5 4v-4H4z',
  retouch: 'M14.5 4.5l5 5a2.8 2.8 0 0 1 0 4l-6 6a2.8 2.8 0 0 1-4 0l-5-5a2.8 2.8 0 0 1 0-4l6-6a2.8 2.8 0 0 1 4 0zM10.5 10.5h.01M13.5 13.5h.01M13.5 10.5h.01M10.5 13.5h.01',
  portrait: 'M8 8a4 4 0 1 0 8 0a4 4 0 1 0-8 0M4 20c1-4 4-6 8-6s7 2 8 6',
  faces: 'M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0M8 14c1 2 2.3 3 4 3s3-1 4-3M9 9.5h.01M15 9.5h.01',
  size: 'M7 2v13a2 2 0 0 0 2 2h13M2 7h13a2 2 0 0 1 2 2v13', text: 'M5 7V5h14v2M12 5v14M9 19h6', draw: 'M4 20l1-5L16 4l4 4L9 19zM14 6l4 4',
  all: 'M5 5h4v4H5zM15 5h4v4h-4zM5 15h4v4H5zM15 15h4v4h-4z', layers: 'M12 4l9 5-9 5-9-5zM3 14l9 5 9-5', share: 'M12 15V4M8 8l4-4 4 4M5 14v5a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-5',
  file: 'M6 3h8l5 5v12a1 1 0 0 1-1 1H6a1 1 0 0 1-1-1V4a1 1 0 0 1 1-1M14 3v5h5', view: 'M2 12c3-5 6-7 10-7s7 2 10 7c-3 5-6 7-10 7s-7-2-10-7zM9 12a3 3 0 1 0 6 0a3 3 0 1 0-6 0',
  wand: 'M4 20L15 9M13 7l4 4M18 3v4M16 5h4M7 4v3M5.5 5.5h3M19 14v3M17.5 15.5h3', contrast: 'M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0M12 3v18M12 8h7.5M12 12h9M12 16h7.5',
  drop: 'M12 3c4 5 6 8 6 11a6 6 0 0 1-12 0c0-3 2-6 6-11z', heat: 'M10 14V5a2 2 0 0 1 4 0v9a4 4 0 1 1-4 0M12 9v8', moon: 'M20 14A8 8 0 1 1 10 4a6.5 6.5 0 0 0 10 10z', sharp: 'M12 4l9 16H3zM12 10v6',
  grain: 'M6 6h.01M12 6h.01M18 6h.01M6 12h.01M12 12h.01M18 12h.01M6 18h.01M12 18h.01M18 18h.01', bw: 'M5 4h14a1 1 0 0 1 1 1v14a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1M4 20L20 4',
  curve: 'M4 4v16h16M6 18C12 18 11 7 20 5', levels: 'M4 20V9l4 5 4-10 4 8 4-4v12z', tap: 'M9 11V5a2 2 0 0 1 4 0v6l5 1.5c1.5.5 2 1.5 1.7 3L19 20h-8l-5-6c1-1.5 2-1.5 3-.5z',
  brush: 'M20 4L10 14M14 4h6v6M9 13c-3 0-4 2-4 4 0 1-1 2-2 2 4 2 8 1 8-3 0-1.5-1-3-2-3z', box: 'M4 6h16v12H4z', oval: 'M3 12a9 6 0 1 0 18 0a9 6 0 1 0-18 0', lasso: 'M12 5c5 0 9 2 9 5.500s-4 5.500-9 5.500-9-2-9-5.500S7 5 12 5M7 15c-2 2 1 4-2 6',
  blur: 'M12 4v16M8 6v12M16 6v12M4 10v4M20 10v4', fill: 'M5 12l7-7 7 7-7 7zM5 12h14M20 17v2', keep: 'M5 12l4 4L19 6', copy: 'M9 9h10v10H9zM5 15V5h10', pic: 'M4 5h16v14H4zM4 16l5-5 4 4 2-2 5 5', swap: 'M4 8h14l-3-3M20 16H6l3 3', none: 'M6 6l12 12M18 6L6 18',
  person: 'M9 7a3 3 0 1 0 6 0a3 3 0 1 0-6 0M6 20c0-5 2-8 6-8s6 3 6 8', spot: 'M9 12a3 3 0 1 0 6 0a3 3 0 1 0-6 0M12 3v3M12 18v3M3 12h3M18 12h3', eraser: 'M8 20l-5-5L14 4l6 6-10 10zM8 10l6 6M10 20h10',
  eyeOff: 'M4 4l16 16M9.5 5.3C14 4 18.5 6.2 22 12c-.9 1.5-1.9 2.700-2.900 3.700M6 7.500C4.500 8.600 3.200 10.100 2 12c3.500 5.800 8 8 12.500 6.700', smile: 'M4 9c4 8 12 8 16 0-5 2-11 2-16 0z', lips: 'M3 12c3-3 5-5 7-5 1 0 1.500.5 2 1 .5-.5 1-1 2-1 2 0 4 2 7 5-3 4-6 5-9 5s-6-1-9-5zM3 12h18',
  left: 'M4 4v5h5M4.500 9A8 8 0 1 1 4 13', right: 'M20 4v5h-5M19.500 9A8 8 0 1 0 20 13', mirror: 'M12 3v18M9 7l-6 10h6zM15 7l6 10h-6z', hat: 'M4 18h16M7 18V7h10v11M7 14h10', dice: 'M5 4h14a1 1 0 0 1 1 1v14a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1M8.500 8.500h.01M15.500 15.500h.01M12 12h.01M15.500 8.500h.01M8.500 15.500h.01',
  r11: 'M5 5h14v14H5z', r45: 'M6 4h12v16H6z', r916: 'M8 3h8v18H8z', r169: 'M3 8h18v8H3z', move: 'M12 3v18M3 12h18M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3', persp: 'M7 5h10l4 14H3zM12 5v14M5 12h14', warp: 'M4 6c5-3 11 3 16 0v12c-5 3-11-3-16 0zM12 6v12',
  pen: 'M12 3l5 9-3 7h-4l-3-7zM12 3v9M9 22h6', shape: 'M3 14a5 5 0 1 0 10 0a5 5 0 1 0-10 0M11 4h9v9h-4', grid: 'M4 4h16v16H4zM4 9.300h16M4 14.700h16M9.300 4v16M14.700 4v16', ruler: 'M3 15L15 3l6 6L9 21zM7 11l2 2M10 8l3 3M13 5l2 2', pick: 'M14 6l4 4M12 8l4 4-8 8H4v-4zM16 4l4 4',
  trash: 'M5 7h14M9 7V4h6v3M7 7l1 13h8l1-13', up: 'M12 19V5M6 11l6-6 6 6', down: 'M12 5v14M6 13l6 6 6-6', plus: 'M12 5v14M5 12h14', lock: 'M6 11h12v9H6zM8.500 11V8a3.500 3.500 0 0 1 7 0v3', mask: 'M4 5h16v14H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0', wave: 'M3 9c3-4 6-4 9 0s6 4 9 0M3 16c3-4 6-4 9 0s6 4 9 0', frame: 'M4 4h16v16H4zM8 8h8v8H8z', dot: 'M3 15h18M7 15V9h10v6', film: 'M4 5h16v14H4zM8 5v14M16 5v14M4 10h4M4 14h4M16 10h4M16 14h4', flash: 'M13 3L5 14h6l-1 7 8-11h-6z'
};
D.eye = D.view;
/* the first match gives a tool its picture */
const ICON = [[/^Add a picture/,'pic'],[/cut-out$/,'cutout'],[/^Keep only/,'cutout'],[/to front/,'up'],[/^Send back/,'down'],[/^Level it/,'dot'],[/^To the middle/,'spot'],[/^Color splash|^Main subject/,'person'],[/^Straighten/,'right'],[/^Marker|^Neon pen/,'draw'],[/^Lens Dist|^Spher|^Whirl|^Glass|^Polar|^Little|^Kaleid/,'wave'],[/^Two halves/,'mirror'],[/^Opacity/,'levels'],[/^Stronger or/,'drop'],[/^Shadows$/,'moon'],[/curve/i,'curve'],[/level|histogram|stretch|equal/i,'levels'],[/improve|enhance|white balance|surprise/i,'wand'],[/surprise/i,'dice'],[/contrast|threshold|posterize/i,'contrast'],[/dark|burn|moody/i,'moon'],[/bright|exposure|light|bloom|flare|dodge|shine/i,'adjust'],[/warm|temperature/i,'heat'],[/remove a person|only this|everyone|subject/i,'person'],[/remove.*photo|remove something|remove tool/i,'retouch'],[/sharp/i,'sharp'],[/grain|noise|despeckle|spread|hurl|slur|dither/i,'grain'],[/black|gray|desat|mono|invert|b&w/i,'bw'],
  [/lasso/i,'lasso'],[/ellip/i,'oval'],[/rectang|draw a box|single|frame|border|instant/i,'frame'],[/blur|soft|feather|smudge/i,'blur'],[/eras|rub away/i,'eraser'],[/background|cut out|refine|quick mask/i,'cutout'],[/mask/i,'mask'],[/turn left|undo|counter/i,'left'],[/turn right|redo|rotat|arbitrary|straighten/i,'right'],[/mirror|flip|upside/i,'mirror'],[/perspective|3d|handle/i,'persp'],[/warp|cage|n-point|push|distort|bend/i,'warp'],[/crop|trim|size|canvas|scale/i,'size'],[/move|offset|align|arrange|snap|resize|free transform|shear/i,'move'],
  [/pen\b|path/i,'pen'],[/shape/i,'shape'],[/type|text|title|font|raster/i,'text'],[/pencil|ink|stroke/i,'draw'],[/brush|paint more|paint over|airbrush|symmetry|dynamics/i,'brush'],[/fill|bucket|gradient|blend|pattern/i,'fill'],[/picker|eyedrop|take a color|sample/i,'pick'],[/hair|skin|redness|foundation|cloth/i,'drop'],[/teeth|mouth|smil/i,'smile'],[/lip/i,'lips'],[/eye|mascara|circles|show|view|visible/i,'eye'],[/blush|spot|pimple|heal/i,'spot'],[/copy|clone|duplicate|patch/i,'copy'],[/tap|magic|object|foreground|quick sel/i,'tap'],
  [/choose nothing|deselect|discard|normal\b|original|no border|reset|clear/i,'none'],[/keep|save|export|jpg|png|webp|tiff|pdf|psd|gif|xcf/i,'keep'],[/rest|inverse|swap|reverse/i,'swap'],[/delete|unoptim/i,'trash'],[/forward|to top/i,'up'],[/send back|to bottom|merge|flatten|anchor/i,'down'],[/new|add|create|group/i,'plus'],[/lock/i,'lock'],[/wave|rippl|whirl|swirl|wind|liquid/i,'wave'],[/guide|grid|checker|mosaic|pixel|tile|matrix/i,'grid'],[/ruler|count|note|measure/i,'ruler'],[/film|animation|playback|movement/i,'film'],[/red|color|hue|chroma|sat|sepia|palette|channel|rgb|sky|white|rose|hsv|lch/i,'drop'],[/photo|picture|image|collage|open|paste|slide|map/i,'pic'],[/zoom|fit|screen|planet|spher|1:1/i,'spot']];
export const icon = (n, topic) => D[(ICON.find((r) => r[0].test(n)) || [0, topic])[1]] || D.looks;
export { D };
