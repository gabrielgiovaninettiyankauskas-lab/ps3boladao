const groups = [
  {id: 'brewology', name: 'Brewology', host: 'store.brewology.com', downloadHost: 'store.brewology.com'},
  {id: 'ps3-world', name: 'PS3 World', host: 'ps3.world', downloadHost: 'dl.ps3.world'},
];

export const normalize = text => text.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();

export function libraries(items) {
  const seen = new Set(), titles = new Set();
  const result = groups.map(({id, name}) => ({id, name, items: []}));
  for (const item of items) {
    const source = new URL(item.source_url);
    const download = new URL(item.download_url);
    const index = groups.findIndex(group => group.host === source.hostname &&
      (group.downloadHost === download.hostname || (group.id === 'brewology' && download.hostname === 'github.com' && /^\/[^/]+\/[^/]+\/releases\/download\/[^/]+\/[^/]+[.]pkg$/i.test(download.pathname) && /^[a-f0-9]{64}$/.test(item.sha256 || ''))));
    if (index < 0 || [source, download].some(url =>
      url.protocol !== 'https:' || url.username || url.password || url.port || url.hash) ||
      !/^[A-Z0-9]{9}$/.test(item.title_id) || !download.pathname.toLowerCase().endsWith('.pkg')) {
      throw new Error('Fonte ou título inválido: ' + item.id);
    }
    const title = normalize(item.name).replace(/[^\p{L}\p{N}]/gu, "");
    if (seen.has(item.title_id) || titles.has(title)) continue;
    titles.add(title);
    seen.add(item.title_id);
    result[index].items.push({...item, platform: 'PS3', type: item.category === 'Port' ? 'port' : 'jogo'});
  }
  for (const library of result) {
    library.items.sort((a,b) => normalize(a.name).localeCompare(normalize(b.name), 'pt-BR'));
    library.count = library.items.length;
    library.games = library.items.filter(item => item.type === 'jogo').length;
  }
  return result.filter(library => library.count);
}
