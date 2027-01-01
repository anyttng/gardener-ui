// The plugin calls the functions on `window` at the end of this file.
// The page answers with choosePlant, closeMenu, menuReady, sortByCount, toggleFavorite and wantPicture, which the plugin provides.

// Prisma UI names few keys in event.key, keyCode is right for all and does not depend on the keyboard layout.
const KEY = { TAB: 9, ENTER: 13, ESC: 27, SPACE: 32, LEFT: 37, UP: 38, RIGHT: 39, DOWN: 40, E: 69, F: 70, R: 82, S: 83 };

const COLUMNS = 4;
const ALL = 'all';
const OTHER = 'other';
const FAVORITES = 'favorites';
const RECENT = 'recent';
const FADE_MS = 120;
const HELD_KEY_MS = 600; // longer than the pause before a held key repeats
const PICTURE_PAUSE_MS = 10;

const byId = (id) => document.getElementById(id);
const menu = byId('menu');
const search = byId('search');
const query = byId('query');
const categoryList = byId('categories');
const plantList = byId('plants');
const emptyNote = byId('empty');
const rail = byId('rail');
const knob = byId('knob');
const lastHint = byId('last-hint');

let texts = {};
let theme = THEMES.default;
let categories = []; // { id, name, icon, words }
const categoryOfPlant = new Map(); // normalized 'file.esm|formid' -> category id
let plants = []; // { id, name, count, key, model, category }
let favorites = new Set(); // plant ids
let recent = []; // plant ids, newest first
let isSortedByCount = false;
let shown = []; // the plants of the chosen category that the search leaves
let chosenCategory = ALL;
let selected = 0;
let isInCategories = false; // where the arrow keys move
let isOpen = false;

const textOf = (key) => texts[key] ?? key;

// Pictures: asked for one at a time, so that drawing many never holds up a frame.

const pictures = new Map(); // plant id -> data URL, '' for a plant that could not be drawn
let wantedPictures = [];
let isDrawing = false;

const wantNextPicture = () => {
  const id = wantedPictures.shift();
  isDrawing = id !== undefined;
  if (isDrawing) window.wantPicture(String(id));
};

const wantPictures = (ids) => {
  wantedPictures = ids.filter((id) => !pictures.has(id));
  if (!isDrawing) wantNextPicture();
};

// Categories

const LONG_WORD = 5; // letters; a shorter one is looked for only where a word begins, so that "oat" is not found in "goat"

// 'Skyrim.esm|077E1C' and 'skyrim.esm|77e1c' are the same plant.
const normalizeKey = (key) => key.toLowerCase().replace(/\|0+(?=.)/, '|');

const splitWords = (text) => text.replace(/([a-z])([A-Z])/g, '$1 $2').toLowerCase().split(/[^\p{L}]+/u).filter(Boolean);

const findCategoryByWords = (text) => {
  const found = splitWords(text);
  const isFound = (word) => found.some((part) => part.startsWith(word) || (word.length >= LONG_WORD && part.includes(word)));
  return categories.find(({ words = [] }) => words.some(isFound))?.id;
};

// The name tells more than the model's file, and the file more than the folders it lies in.
const categorize = ({ key, name, model }) => {
  const folders = model.split(/[\\/]/);
  const file = folders.pop();
  return categoryOfPlant.get(normalizeKey(key)) ?? findCategoryByWords(name) ?? findCategoryByWords(file) ?? findCategoryByWords(folders.join(' ')) ?? OTHER;
};

// The player's own lists stand above the divider.
const OWN_CATEGORIES = [
  { id: ALL, name: '$GardenerUI_All', icon: ALL },
  { id: FAVORITES, name: '$GardenerUI_Favorites', icon: 'star' },
  { id: RECENT, name: '$GardenerUI_Recent', icon: 'clock' },
];

const plantsIn = (categoryId) => {
  if (categoryId === ALL) return plants;
  if (categoryId === FAVORITES) return plants.filter(({ id }) => favorites.has(id));
  if (categoryId === RECENT) return recent.map((id) => plants.find((plant) => plant.id === id)).filter(Boolean);
  return plants.filter(({ category }) => category === categoryId);
};

const countOf = (categoryId) => plantsIn(categoryId).length;
const isVisible = ({ id }) => id === ALL || countOf(id) > 0;
const visibleCategories = () => [...OWN_CATEGORIES, ...categories].filter(isVisible);

const renderCategories = () => {
  const rows = visibleCategories().map(({ id, name, icon }) => {
    const row = document.createElement('button');
    const label = document.createElement('span');
    const amount = document.createElement('span');
    label.textContent = textOf(name);
    amount.className = 'amount';
    amount.textContent = countOf(id);
    row.className = id === chosenCategory ? 'category active' : 'category';
    row.innerHTML = drawIcon(icon);
    row.append(label, amount);
    row.addEventListener('click', () => chooseCategory(id));
    return row;
  });
  const divider = document.createElement('div');
  divider.className = 'divider';
  rows.splice(OWN_CATEGORIES.filter(isVisible).length, 0, divider);
  categoryList.replaceChildren(...rows);
};

const chooseCategory = (id) => {
  query.blur();
  chosenCategory = id;
  selected = 0;
  render();
};

const moveCategory = (step) => {
  const ids = visibleCategories().map(({ id }) => id);
  const next = ids.indexOf(chosenCategory) + step;
  if (next < 0 || next >= ids.length) return;
  const wasInCategories = isInCategories;
  chooseCategory(ids[next]);
  enterCategories(wasInCategories);
};

// Plants

const findShown = () => {
  const wanted = query.value.trim().toLowerCase();
  return plantsIn(chosenCategory).filter(({ name }) => name.toLowerCase().includes(wanted));
};

const sortPlants = () => {
  const byName = (a, b) => a.name.localeCompare(b.name);
  plants.sort((a, b) => (isSortedByCount && b.count - a.count) || byName(a, b));
};

const createTile = ({ id, name, count }, index) => {
  const tile = document.createElement('button');
  const image = new Image();
  const amount = document.createElement('span');
  const label = document.createElement('span');
  if (pictures.get(id)) image.src = pictures.get(id);
  amount.className = 'amount';
  amount.textContent = count;
  label.className = 'name';
  label.textContent = name;
  tile.className = favorites.has(id) ? 'plant favorite' : 'plant';
  tile.dataset.id = id;
  tile.innerHTML = drawOnCorners('tip', 24, theme.tip);
  tile.prepend(image, amount, label);
  tile.insertAdjacentHTML('beforeend', `<svg class="star" viewBox="0 0 24 24">${ICONS.star}</svg>`);
  tile.lastChild.addEventListener('click', (event) => {
    event.stopPropagation();
    switchFavorite(id);
  });
  tile.addEventListener('mousemove', () => select(index, false));
  tile.addEventListener('click', () => plant(id));
  return tile;
};

const enterCategories = (isEntered) => {
  isInCategories = isEntered;
  menu.classList.toggle('in-categories', isEntered);
};

const select = (index, scroll = true) => {
  enterCategories(false);
  if (!shown.length) return;
  plantList.children[selected]?.classList.remove('active');
  selected = Math.max(0, Math.min(index, shown.length - 1));
  const tile = plantList.children[selected];
  tile.classList.add('active');
  if (scroll) tile.scrollIntoView({ block: 'nearest' });
};

const moveKnob = () => {
  const hidden = plantList.scrollHeight - plantList.clientHeight;
  rail.hidden = hidden <= 1;
  knob.style.top = `${4 + 92 * (plantList.scrollTop / Math.max(hidden, 1))}%`;
};

const renderPlants = () => {
  shown = findShown();
  plantList.replaceChildren(...shown.map(createTile));
  plantList.hidden = !shown.length;
  emptyNote.hidden = shown.length > 0;
  emptyNote.textContent = textOf(plants.length ? '$GardenerUI_NothingFound' : '$GardenerUI_NothingToPlant');
  plantList.scrollTop = 0;
  select(selected);
  moveKnob();
};

const nameSearch = () => {
  const category = visibleCategories().find(({ id }) => id === chosenCategory);
  query.placeholder = category && chosenCategory !== ALL ? textOf('$GardenerUI_SearchIn').replace('{}', textOf(category.name)) : textOf('$GardenerUI_Search');
};

const findLast = () => plants.find(({ id }) => id === recent[0]);

const renderHints = () => {
  const last = findLast();
  lastHint.classList.toggle('off', !last);
  byId('last-name').textContent = last?.name ?? '';
  byId('sort-name').textContent = textOf(isSortedByCount ? '$GardenerUI_ByCount' : '$GardenerUI_ByName');
};

const render = () => {
  nameSearch();
  renderHints();
  renderCategories();
  renderPlants();
};

const switchFavorite = (id) => {
  if (!favorites.delete(id)) favorites.add(id);
  window.toggleFavorite(String(id));
  if (!countOf(chosenCategory)) chosenCategory = ALL;
  const index = chosenCategory === FAVORITES ? selected : shown.findIndex((plant) => plant.id === id);
  const scroll = plantList.scrollTop;
  selected = index;
  render();
  plantList.scrollTop = scroll;
};

const toggleSelectedFavorite = () => shown.length && switchFavorite(shown[selected].id);

const toggleSorting = () => {
  isSortedByCount = !isSortedByCount;
  window.sortByCount(String(isSortedByCount));
  sortPlants();
  selected = 0;
  render();
};

// Opening and closing. The closed page is transparent, so that an old picture of it is never seen on the next opening.

const close = (report) => {
  if (!isOpen) return;
  isOpen = false;
  query.blur();
  menu.classList.add('closed');
  setTimeout(report, FADE_MS);
};

const plant = (id) => close(() => window.choosePlant(String(id)));
const plantSelected = () => {
  if (isInCategories) enterCategories(false);
  else if (shown.length) plant(shown[selected].id);
};
const plantLast = () => {
  const last = findLast();
  if (last) plant(last.id);
};
const leave = () => close(() => window.closeMenu(''));

// Input

const move = (code) => {
  if (isInCategories) {
    if (code === KEY.UP) moveCategory(-1);
    if (code === KEY.DOWN) moveCategory(1);
    if (code === KEY.RIGHT && shown.length) enterCategories(false);
    return;
  }
  if (code === KEY.LEFT && selected % COLUMNS === 0) {
    enterCategories(true);
    return;
  }
  const isInRow = (index) => index >= 0 && index < shown.length && Math.floor(index / COLUMNS) === Math.floor(selected / COLUMNS);
  if (code === KEY.LEFT && isInRow(selected - 1)) select(selected - 1);
  if (code === KEY.RIGHT && isInRow(selected + 1)) select(selected + 1);
  if (code === KEY.UP && selected >= COLUMNS) select(selected - COLUMNS);
  if (code === KEY.DOWN) {
    const isLastRow = Math.floor(selected / COLUMNS) === Math.floor((shown.length - 1) / COLUMNS);
    if (!isLastRow) select(selected + COLUMNS);
  }
};

// Keys that plant act when they are let go after a press that began in the menu: the press that opened the menu
// must not plant, and the press that plants must not reach the game.
const ON_RELEASE = { [KEY.E]: plantSelected, [KEY.ENTER]: plantSelected, [KEY.R]: plantLast };
const heldKeys = new Map(); // keyCode -> { isPressed, lastDown }

const pressKey = (keyCode) => {
  const now = performance.now();
  const held = heldKeys.get(keyCode);
  const isFresh = !held || now - held.lastDown > HELD_KEY_MS;
  heldKeys.set(keyCode, { isPressed: isFresh || held.isPressed, lastDown: now });
};

const releaseKey = (keyCode) => {
  const isPressed = heldKeys.get(keyCode)?.isPressed;
  heldKeys.delete(keyCode);
  if (isPressed && !isTyping()) ON_RELEASE[keyCode]();
};

const isTyping = () => document.activeElement === query;

window.addEventListener('keydown', (event) => {
  if (!isOpen) return;
  const { keyCode } = event;
  if (keyCode === KEY.TAB) {
    event.preventDefault();
    leave();
    return;
  }
  if (isTyping()) {
    if (![KEY.ESC, KEY.ENTER, KEY.DOWN].includes(keyCode)) return;
    event.preventDefault();
    query.blur();
    return;
  }
  if (keyCode === KEY.ESC) leave();
  else if (keyCode in ON_RELEASE) pressKey(keyCode);
  else if (keyCode === KEY.F && !event.repeat) toggleSelectedFavorite();
  else if (keyCode === KEY.S && !event.repeat) toggleSorting();
  else if (keyCode === KEY.SPACE) {
    event.preventDefault();
    query.focus();
  } else move(keyCode);
});

window.addEventListener('keyup', ({ keyCode }) => {
  if (isOpen && keyCode in ON_RELEASE) releaseKey(keyCode);
});

// A clicked button would keep the focus and answer to Space and Enter by itself.
menu.addEventListener('mousedown', (event) => {
  if (search.contains(event.target)) return;
  event.preventDefault();
  query.blur();
});

query.addEventListener('input', () => {
  selected = 0;
  render();
});
query.addEventListener('focus', () => search.classList.add('active'));
query.addEventListener('blur', () => search.classList.remove('active'));
plantList.addEventListener('scroll', moveKnob);
byId('plant-hint').addEventListener('click', plantSelected);
lastHint.addEventListener('click', plantLast);
byId('favorite-hint').addEventListener('click', toggleSelectedFavorite);
byId('sort-hint').addEventListener('click', toggleSorting);
byId('close-hint').addEventListener('click', leave);

// Called by the plugin

window.setTexts = (json) => {
  texts = JSON.parse(json);
  for (const element of document.querySelectorAll('[data-text]')) element.textContent = textOf(element.dataset.text);
};

const addCategory = ({ id, name, icon, words }) => {
  const known = categories.find((category) => category.id === id);
  if (!id || (!known && !name)) throw new Error('a category needs an id and a name');
  if (words && !Array.isArray(words)) throw new Error(`the words of ${id} are not a list`);
  const category = known ?? { id, words: [] };
  if (name) category.name = name;
  if (icon) category.icon = icon;
  if (words) category.words = [...category.words, ...words.map((word) => word.toLowerCase())];
  if (!known) categories.push(category);
};

// Every file may add categories, add words to one that exists, and say where a plant belongs.
// A broken file is reported and the others still count.
window.setCategories = (json) => {
  const placed = [];
  for (const { name, content } of JSON.parse(json)) {
    try {
      const file = JSON.parse(content);
      (file.categories ?? []).forEach(addCategory);
      for (const [key, category] of Object.entries(file.plants ?? {})) placed.push({ name, key, category });
    } catch (error) {
      console.error(`${name}: ${error.message}`);
    }
  }
  for (const { name, key, category } of placed) {
    if (categories.some(({ id }) => id === category)) categoryOfPlant.set(normalizeKey(key), category);
    else console.error(`${name}: ${key} is placed in "${category}", which is not a category`);
  }
  const other = categories.findIndex(({ id }) => id === OTHER);
  if (other >= 0) categories.push(...categories.splice(other, 1));
};

window.preparePictures = (json) => {
  if (!isOpen) wantPictures(JSON.parse(json));
};

window.showPicture = (argument) => {
  const split = argument.indexOf('|');
  const id = Number(argument.slice(0, split));
  const url = argument.slice(split + 1);
  pictures.set(id, url);
  const image = plantList.querySelector(`[data-id="${id}"] img`);
  if (image && url) image.src = url;
  setTimeout(wantNextPicture, PICTURE_PAUSE_MS);
};

window.openMenu = (json) => {
  const menuState = JSON.parse(json);
  favorites = new Set(menuState.favorites);
  recent = menuState.recent;
  isSortedByCount = menuState.sortByCount;
  plants = menuState.plants.map((plant) => ({ ...plant, category: categorize(plant) }));
  sortPlants();
  query.value = '';
  selected = 0;
  if (!countOf(chosenCategory)) chosenCategory = ALL;
  heldKeys.clear();
  heldKeys.set(KEY.E, { isPressed: false, lastDown: performance.now() });
  render();
  wantPictures(shown.concat(plants.filter((plant) => !shown.includes(plant))).map(({ id }) => id));
  isOpen = true;
  menu.classList.remove('closed');
  window.menuReady('');
};

window.setTheme = (name) => {
  if (!(name in THEMES)) console.error(`no theme is named "${name}"`);
  theme = THEMES[name] ?? THEMES.default;
  document.documentElement.className = `theme-${name}`;
  for (const corner of menu.querySelectorAll('.corner')) corner.remove();
  menu.insertAdjacentHTML('afterbegin', drawOnCorners('corner', 74, theme.corner));
};

window.setTheme('default');
