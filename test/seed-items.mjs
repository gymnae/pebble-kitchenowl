// Puts sample items (with KitchenOwl icon names) on list 1 of a test server, for screenshots.
//   KO_URL=http://localhost:8080 node test/seed-items.mjs
const KO = process.env.KO_URL;
const call = async (method, path, token, body) => {
  const r = await fetch(KO + '/api' + path, {
    method, headers: { 'Content-Type': 'application/json', ...(token ? { Authorization: 'Bearer ' + token } : {}) },
    body: body ? JSON.stringify(body) : undefined,
  });
  return r.json();
};
const { access_token: t } = await call('POST', '/auth', null, { username: 'pebble', password: 'secret-pw-123', device: 'seed' });
const items = [
  ['Milk', 'milk', '2'], ['Bread', 'bread', ''], ['Eggs', 'eggs', '10'], ['Cheese', 'cheese', '200g'],
  ['Bananas', 'banana', ''], ['Tomatoes', 'tomato', '500g'], ['Carrots', 'carrot', ''], ['Butter', 'butter', ''],
  ['Pasta', 'pasta', '500g'], ['Toilet paper', 'toilet_paper', ''], ['Chicken', 'chicken', ''], ['Onions', 'onion', '3'],
];
for (const [name, icon, desc] of items) {
  const found = await call('GET', '/household/1/item/search?query=' + encodeURIComponent(name), t);
  let item = (found || []).find((i) => i.name === name);
  if (!item) item = await call('POST', '/household/1/item', t, { name, icon });
  else await call('POST', '/item/' + item.id, t, { icon });
  await call('POST', '/shoppinglist/1/add-item-by-name', t, { name, description: desc });
  if (desc) await call('POST', `/shoppinglist/1/item/${item.id}`, t, { description: desc });
}
// a few removed items so "Recent" has entries
for (const name of ['Apple', 'Coffee', 'Rice']) {
  const it = await call('POST', '/shoppinglist/1/add-item-by-name', t, { name });
  await call('DELETE', '/shoppinglist/1/item', t, { item_id: it.id });
}
console.log('seeded', items.length, 'items');
