import { readFile, writeFile } from 'node:fs/promises';
import { normalize } from './catalog.mjs';

const highlights = [
  'Grand Theft Auto', 'The Last of Us', 'God of War', 'Uncharted', 'Red Dead Redemption',
  'Call of Duty', 'Battlefield', 'FIFA', 'Pro Evolution Soccer', 'Gran Turismo', 'Need for Speed',
  'Resident Evil', "Assassin's Creed", 'Mortal Kombat', 'Tekken', 'Dark Souls', 'Metal Gear',
  'Far Cry', 'Batman: Arkham', 'Dragon Ball', 'Naruto', 'Minecraft', 'Skyrim', 'Fallout',
];
const html = value => value.replaceAll('&', '&amp;').replaceAll('<', '&lt;')
  .replaceAll('>', '&gt;').replaceAll('"', '&quot;');

export async function publishCommercial(source, output, stylePath) {
  let data;
  try { data = JSON.parse(await readFile(new URL('catalogo-comercial.json', source), 'utf8')); }
  catch (error) { if (error.code === 'ENOENT') return ''; throw error; }
  const seen = new Set();
  if (data.schema !== 1 || !Array.isArray(data.items) || data.items.length < 500 ||
    data.items.length > 10000 || data.items.some(item => typeof item.name !== 'string' ||
      !item.name.trim() || item.name.length > 220 || !/^Q[1-9][0-9]*$/.test(item.id) ||
      seen.has(item.id) || !seen.add(item.id))) throw new Error('Catálogo informativo inválido');
  const sorted = [...data.items].sort((a,b) => a.name.localeCompare(b.name, 'pt-BR'));
  const featured = highlights.map(name => sorted.find(item => normalize(item.name).startsWith(normalize(name)))).filter(Boolean);
  const link = item => `<li><a href="https://www.wikidata.org/wiki/${item.id}">${html(item.name)}</a> <small>${item.id}</small></li>`;
  await writeFile(new URL('comercial.html',output),
    `<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Catálogo PS3 | PS3 Boladão</title><link rel="stylesheet" href="/${stylePath}"><body><main class="shell section"><p><a href="/#bibliotecas">← Bibliotecas</a></p><h1>Catálogo de PS3</h1><p>${sorted.length.toLocaleString('pt-BR')} registros informativos. Os nomes levam às fichas do Wikidata.</p><p>Use <strong>Localizar na página</strong> no navegador (Ctrl+F no computador). <a href="/bibliotecas/comercial.json" download>Baixar metadados JSON</a></p><h2>Franquias em destaque</h2><p>Seleção editorial por franquia.</p><ul>${featured.map(link).join('')}</ul><h2>Todos os títulos</h2><ol>${sorted.map(link).join('')}</ol><p>Dados estruturados Wikidata, CC0.</p></main></body></html>`);
  await writeFile(new URL('bibliotecas/comercial.json',output),JSON.stringify({
    ...data, availability:'metadata-only',
  }) + '\n');
  let gameDBLink = '';
  try {
    const gd=JSON.parse(await readFile(new URL('catalogo-gamedb.json', source), 'utf8'));
    if (gd.schema !== 1 || gd.availability !== 'metadata-only') throw new Error('GameDB inválido');
    const blocks=[];
    for (const platform of ['PS1','PS2','PS3']) {
      const rows=gd.platforms[platform];
      if (!Array.isArray(rows) || rows.length < 1000 || rows.length > 20000 ||
          rows.some(row => typeof row.name !== 'string' || !row.name || !Array.isArray(row.serials) ||
            !row.serials.length || row.serials.some(serial => !/^[A-Z]{4}-[0-9]{5}$/.test(serial))))
        throw new Error('GameDB inválido por plataforma');
      blocks.push(`<h2>${platform} · ${rows.length.toLocaleString('pt-BR')} títulos</h2><ol>${rows.map(row=>`<li>${html(row.name)} <small>${row.serials.join(', ')}</small></li>`).join('')}</ol>`);
    }
    await writeFile(new URL('gamedb.html', output),
      `<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Identificação PS1, PS2 e PS3 | PS3 Boladão</title><link rel="stylesheet" href="/${stylePath}"><body><main class="shell section"><p><a href="/#bibliotecas">← Bibliotecas</a></p><h1>Identificação de jogos por plataforma</h1><p>Fichas e seriais, sem arquivos de jogos. Use Ctrl+F para buscar. Dados: <a href="https://github.com/niemasd/GameDB">GameDB</a>, com fontes e créditos nos repositórios <a href="https://github.com/niemasd/GameDB-PSX">PS1</a>, <a href="https://github.com/niemasd/GameDB-PS2">PS2</a> e <a href="https://github.com/niemasd/GameDB-PS3">PS3</a>, incluindo <a href="https://redump.org/">Redump</a>.</p>${blocks.join('')}</main></body></html>`);
    await writeFile(new URL('bibliotecas/gamedb.json',output),JSON.stringify(gd)+'\n');
    gameDBLink='<p><a class="button outline" href="/gamedb.html">Identificar títulos PS1, PS2 e PS3 · GameDB / Redump</a></p>';
  } catch(error) { if (error.code !== 'ENOENT') throw error; }
  return gameDBLink + `<p><a class="button outline" href="/comercial.html">Explorar catálogo comercial · ${sorted.length.toLocaleString('pt-BR')} registros</a></p>`;
}
