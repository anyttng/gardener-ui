// Line drawings of the menu, as the contents of an SVG.
const ICONS = {
  all: '<path d="M4 20C4 10 10 4 20 4c0 10-6 16-14 15M4 20 14 10"/>',
  star: '<path d="m12 3 2.7 5.8 6.3.8-4.6 4.4 1.2 6.3-5.6-3.1-5.6 3.1 1.2-6.3L3 9.6l6.3-.8z"/>',
  clock: '<path d="M4 12a8 8 0 1 1 2.5 5.8M4 12l-2-2m2 2 2-2M12 7.5V12l3 2"/>',
  carrot: '<path d="M14 9 5 20l-1-1 8-11c1-1.5 4 .5 2 1zM14 9c0-3 1-5 3-6M14 9c2-1 5-1 7 0M14 9c1-2 3-4 5-4M8.5 14l1.5 1M10.5 11.500l1.5 1"/>',
  grain: '<path d="M5 21 14 9M14 9c-.5-2.5.5-5 3-6 .8 2.5 0 4.8-3 6zM11 13c-2-1.3-2.6-3.6-1.4-5.800C11.5 8.5 12 10.7 11 13zM11 13c2.3.6 4.5-.3 5.6-2.6-2.3-.8-4.5.2-5.6 2.600zM8 17c-2-1.3-2.6-3.6-1.4-5.800C8.5 12.5 9 14.7 8 17zM8 17c2.3.6 4.5-.3 5.6-2.6-2.3-.8-4.5.2-5.6 2.600z"/>',
  flower: '<circle cx="12" cy="12" r="2.2"/><path d="M12 9.800c-3-2-2.5-6.3 0-6.8 2.5.5 3 4.8 0 6.800zM14.1 11.300c1-3.5 5.2-4.3 6.4-2.1.3 2.5-3.6 4.4-6.4 2.100zM13.3 13.800c3.6.2 5.8 4 4.1 5.8-2.3 1-5.3-2.2-4.1-5.800zM10.7 13.800c1.2 3.6-1.8 6.8-4.1 5.8-1.7-1.8.5-5.6 4.1-5.800zM9.9 11.300c-2.8 2.3-6.7.4-6.4-2.1 1.2-2.2 5.4-1.4 6.4 2.100z"/>',
  herb: '<path d="M12 21V11M12 15c-4 .5-7-1.5-8-6 4-.5 7 1.5 8 6zM12 12c0-4 2.5-7.5 7.5-8.5.5 5-2.5 8-7.5 8.500z"/>',
  mushroom: '<path d="M3 12c0-5 4-8 9-8s9 3 9 8c-3 1.3-15 1.3-18 0zM9.5 13v4c0 2-1 3-1 4h7c0-1-1-2-1-4v-4M8 8.500h.1M13 7h.1M16 9.500h.1"/>',
  berry: '<circle cx="8" cy="11" r="3"/><circle cx="15" cy="10" r="3"/><circle cx="11.5" cy="16.5" r="3"/><circle cx="18" cy="16" r="2.5"/><path d="M12 7c0-2 1-3.5 3-4M8 8c1-2 2.5-3 4-3"/>',
  tree: '<path d="M12 3 7.5 9H10l-4 5h3l-4 5h14l-4-5h3l-4-5h2.500zM12 19v3"/>',
  other: '<path d="m12 3 8 4.500v9L12 21l-8-4.500v-9zM4 7.500l8 4.5 8-4.500M12 12v9"/>',
};

// The drawings of each theme; its colors, font and lines are in style.css and themes/<name>.css.
// A corner is drawn on a grid of 74 units, the tip of a chosen tile on one of 24.
const THEMES = {
  // The knot of the vanilla message box. The panel's own border runs along 18.
  default: {
    corner: '<path class="plate" d="M5 4h37v10h15L48 40 25 57V42H5z"/><path d="M15.5 34H11V10h24v12M31 16h-4v15.5M23 25.5h-5V74M39 18h35M21 35h15.5v-5M31 26.5h20.5C46 38 40 45 27 51.5V38"/>',
    tip: '<path d="M2 20V2h18M2 20l5-5V7h8l5-5"/>',
  },
  // The stepped corners of Vel'dun UI. The panel's own border runs along the edge.
  veldun: {
    corner: '<path d="M1 74V34l6-6V15l8-8h13l6-6h40"/><path stroke-width="1.5" d="M14 48V37l6-6V24l4-4h7l6-6h11M30 24l6 6-6 6-6-6z"/>',
    tip: '<path d="M5 19V12L12 5h7M5 7.5 7.5 5"/>',
  },
};

const SIDES = ['tl', 'tr', 'bl', 'br'];

const drawIcon = (name) => `<svg viewBox="0 0 24 24">${ICONS[name] ?? ICONS.other}</svg>`;
const drawOnCorners = (className, size, content) => SIDES.map((side) => `<svg class="${className} ${side}" viewBox="0 0 ${size} ${size}">${content}</svg>`).join('');
