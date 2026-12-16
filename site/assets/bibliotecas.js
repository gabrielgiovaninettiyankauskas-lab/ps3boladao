(() => {
  const input = document.getElementById('buscar-jogo');
  const filter = document.getElementById('filtrar-biblioteca');
  const previous = document.getElementById('catalogo-anterior');
  const next = document.getElementById('catalogo-proxima');
  const caption = document.getElementById('catalogo-resultado');
  const cards = Array.from(document.querySelectorAll('.catalog-cards article'));
  const normalize = value => value.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
  const titles = cards.map(card => normalize(card.querySelector('h3').textContent));
  const pageSize = 12;
  let page = 0;

  function update(reset) {
    if (reset) page = 0;
    const term = normalize(input.value.trim());
    const matches = cards.filter((card, index) => (!filter.value ||
      card.dataset.library === filter.value) && titles[index].includes(term));
    const pages = Math.ceil(matches.length / pageSize);
    const visible = new Set(matches.slice(page * pageSize, (page + 1) * pageSize));
    for (const card of cards) card.hidden = !visible.has(card);
    caption.textContent = matches.length ? `${matches.length} títulos · Página ${page + 1} de ${pages}` : 'Nenhum título encontrado.';
    previous.disabled = page === 0;
    next.disabled = page + 1 >= pages;
  }

  input.addEventListener('input', () => update(true));
  filter.addEventListener('change', () => update(true));
  previous.addEventListener('click', () => {--page; update(false);});
  next.addEventListener('click', () => {++page; update(false);});
  document.getElementById('catalogo-controles').hidden = false;
  update(true);
})();
