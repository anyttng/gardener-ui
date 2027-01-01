// The plugin calls the functions on `window` at the end of this file.
// The page answers with choosePlant, closeMenu, menuReady and wantPicture, which the plugin provides.

// Prisma UI names few keys in event.key, keyCode is right for all and does not depend on the keyboard layout.
const KEY = { TAB: 9, ENTER: 13, ESC: 27, SPACE: 32, LEFT: 37, UP: 38, RIGHT: 39, DOWN: 40, E: 69 };

const COLUMNS = 4;
const ALL = 'all';
const OTHER = 'other';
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

let texts = {};
let categories = []; // { id, name, icon, words }
const categoryOfPlant = new Map(); // 'File.esm|FormId' -> category id
let plants = []; // { id, name, count, key, model, category }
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

const categorize = ({ key, name, model }) => {
  const named = categoryOfPlant.get(key);
  if (named) return named;
  const description = `${model} ${name}`.toLowerCase();
  const matching = categories.find(({ words = [] }) => words.some((word) => description.includes(word)));
  return matching?.id ?? OTHER;
};

const visibleCategories = () => {
  const used = categories.filter(({ id }) => plants.some((plant) => plant.category === id));
  return [{ id: ALL, name: '$GardenerUI_All', icon: ALL }, ...used];
};

const countOf = (categoryId) => (categoryId === ALL ? plants : plants.filter(({ category }) => category === categoryId)).length;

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
  rows.splice(1, 0, divider);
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
  return plants.filter(({ name, category }) => (chosenCategory === ALL || category === chosenCategory) && name.toLowerCase().includes(wanted));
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
  tile.className = 'plant';
  tile.dataset.id = id;
  tile.innerHTML = drawOnCorners('tip', 24, TIP);
  tile.prepend(image, amount, label);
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
  const category = categories.find(({ id }) => id === chosenCategory);
  query.placeholder = category ? textOf('$GardenerUI_SearchIn').replace('{}', textOf(category.name)) : textOf('$GardenerUI_Search');
};

const render = () => {
  nameSearch();
  renderCategories();
  renderPlants();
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

// The key that opens the menu also plants. It acts when it is let go after a press that began in the menu,
// so that neither the press that opened it plants, nor the press that plants reaches the game.
const plantKey = { isHeld: false, isPressed: false, lastDown: 0 };

const pressPlantKey = () => {
  const now = performance.now();
  const isFresh = !plantKey.isHeld || now - plantKey.lastDown > HELD_KEY_MS;
  plantKey.lastDown = now;
  plantKey.isHeld = true;
  if (isFresh) plantKey.isPressed = true;
};

const releasePlantKey = () => {
  const { isPressed } = plantKey;
  plantKey.isHeld = false;
  plantKey.isPressed = false;
  if (isPressed) plantSelected();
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
  else if (keyCode === KEY.E || keyCode === KEY.ENTER) pressPlantKey();
  else if (keyCode === KEY.SPACE) {
    event.preventDefault();
    query.focus();
  } else move(keyCode);
});

window.addEventListener('keyup', ({ keyCode }) => {
  if (!isOpen || (keyCode !== KEY.E && keyCode !== KEY.ENTER)) return;
  if (isTyping()) plantKey.isPressed = false;
  releasePlantKey();
});

query.addEventListener('input', () => {
  selected = 0;
  render();
});
query.addEventListener('focus', () => search.classList.add('active'));
query.addEventListener('blur', () => search.classList.remove('active'));
plantList.addEventListener('scroll', moveKnob);

// Called by the plugin

window.setTexts = (json) => {
  texts = JSON.parse(json);
  for (const element of document.querySelectorAll('[data-text]')) element.textContent = textOf(element.dataset.text);
};

// Every file may add categories, or change one with the same id, and say where a plant belongs.
window.setCategories = (json) => {
  for (const file of JSON.parse(json)) {
    try {
      const { categories: added = [], plants: placed = {} } = JSON.parse(file.content);
      for (const category of added) {
        const known = categories.find(({ id }) => id === category.id);
        if (known) Object.assign(known, category);
        else categories.push(category);
      }
      for (const [key, category] of Object.entries(placed)) categoryOfPlant.set(key, category);
    } catch (error) {
      console.error(`${file.name}: ${error.message}`);
    }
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
  plants = JSON.parse(json).map((plant) => ({ ...plant, category: categorize(plant) }));
  plants.sort((a, b) => a.name.localeCompare(b.name));
  query.value = '';
  selected = 0;
  if (!countOf(chosenCategory)) chosenCategory = ALL;
  Object.assign(plantKey, { isHeld: true, isPressed: false, lastDown: performance.now() });
  render();
  wantPictures(shown.concat(plants.filter((plant) => !shown.includes(plant))).map(({ id }) => id));
  isOpen = true;
  menu.classList.remove('closed');
  window.menuReady('');
};

menu.insertAdjacentHTML('afterbegin', drawOnCorners('corner', 74, CORNER));
