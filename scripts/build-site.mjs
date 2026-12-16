import { cp, mkdir, readFile, writeFile } from 'node:fs/promises';
import { createHash } from 'node:crypto';
import { pathToFileURL } from 'node:url';
import { libraries } from './catalog.mjs';

const repo = 'https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao';
const canonical = 'https://ps3boladao.netlify.app';
const source = new URL('../site/', import.meta.url);
const escapeHtml = text => text.replaceAll('&', '&amp;').replaceAll('<', '&lt;')
  .replaceAll('>', '&gt;').replaceAll('"', '&quot;');

async function catalogCards(groups) {
  return (await Promise.all(groups.flatMap(group => group.items.map(async item => {
    const id = item.title_id;
    const artwork = typeof id === 'string' && /^[A-Z0-9]{9}$/.test(id)
      ? `assets/catalogo/${id}.png` : null;
    const available = artwork && await readFile(new URL(artwork, source)).then(
      () => true, error => { if (error.code === 'ENOENT') return false; throw error; });
    const name = escapeHtml(item.name);
    const display = available
      ? `<img src="/${artwork}" width="320" height="176" loading="lazy" alt="">`
      : '<p>Imagem ainda indisponível.</p>';
    return `<article data-library="${group.id}">${display}<h3>${name}</h3><a href="${escapeHtml(item.source_url)}">Ver página de origem</a></article>`;
  })))).join('\n');
}

function productionOrigin(environment) {
  const address = new URL(environment.SITE_ORIGIN || environment.URL || canonical);
  if (address.protocol !== 'https:' || address.username || address.password ||
      address.pathname !== '/' || address.search || address.hash) {
    throw new Error('SITE_ORIGIN deve ser a origem HTTPS de produção');
  }
  return address.origin;
}

export async function build(output, env = process.env) {
  const origin = productionOrigin(env);
  const release = JSON.parse(await readFile(new URL('release.json', source), 'utf8'));
  if (!/^[0-9]+\.[0-9]+\.[0-9]+$/.test(release.version) ||
      release.tag !== `v${release.version}-preview` ||
      !/^PS3_BOLADAO_[\w-]+\.pkg$/.test(release.pkg) ||
      !/^PS3_BOLADAO_[\w-]+\.zip$/.test(release.zip) ||
      !/^[a-f0-9]{64}$/.test(release.sha256) || typeof release.public !== 'boolean') {
    throw new Error('Metadados do pré-release inválidos');
  }
  const assets = repo + '/releases/download/' + release.tag + '/';
  const download = release.public
    ? `<a class="button primary" href="${assets}${release.pkg}">Baixar PKG gratuito ↓</a>
       <a class="button outline" href="${assets}${release.zip}">ZIP completo ↓</a>`
    : '<p>O PKG ainda aguarda publicação no GitHub Releases.</p>';
  const checksum = release.public ? `<code>${release.sha256}</code>` : '';
  await mkdir(output, { recursive: true });
  const stylesheet = await readFile(new URL('assets/site.css', source), 'utf8');
  const digest = createHash('sha256').update(stylesheet).digest('hex').slice(0, 12);
  const stylePath = `assets/site.${digest}.css`;
  await cp(new URL('assets/', source), new URL('assets/', output), {
    recursive: true,
    filter: file => !file.endsWith('site.css'),
  });
  await writeFile(new URL(stylePath, output), stylesheet);
  const {items} = JSON.parse(await readFile(new URL('../native/catalogo-inicial.json', import.meta.url), 'utf8'));
  const groups = libraries(items);
  await mkdir(new URL('bibliotecas/', output), {recursive:true});
  for (const group of groups) {
    const catalog = group.items.map(item => ({
      ...item, cover_url: null, availability: 'source-verified',
    }));
    for (const item of catalog) {
      const artwork = `assets/catalogo/${item.title_id}.png`;
      item.cover_url = await readFile(new URL(artwork, source)).then(
        () => `${origin}/${artwork}`, error => { if (error.code === 'ENOENT') return null; throw error; });
    }
    await writeFile(new URL(`bibliotecas/${group.id}.json`, output),
      JSON.stringify({schema: 1, library: group.name, items: catalog}) + '\n');
  }
  const libraryLinks = groups.map(group => `<li><strong>${group.name}</strong> · ${group.games} jogos · ${group.count} conteúdos · <a href="/bibliotecas/${group.id}.json" download>Baixar biblioteca</a></li>`).join('\n');
  const options = groups.map(group => `<option value="${group.id}">${group.name}</option>`).join('');
  const page = await readFile(new URL('index.html', source), 'utf8');
  await writeFile(new URL('index.html', output), page.replaceAll('__ORIGIN__', origin)
    .replaceAll('__VERSION__', release.version)
    .replace('__CATALOG_CARDS__', await catalogCards(groups))
    .replace('__LIBRARY_LINKS__', libraryLinks).replace('__LIBRARY_OPTIONS__', options)
    .replaceAll('__STYLESHEET__', '/' + stylePath)
    .replaceAll('__REPO__', repo).replace('__DOWNLOAD__', download).replace('__CHECKSUM__', checksum));
  const notFound = await readFile(new URL('404.html', source), 'utf8');
  await writeFile(new URL('404.html', output), notFound.replaceAll('__STYLESHEET__', '/' + stylePath));
  await writeFile(new URL('sitemap.xml', output),
    `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9"><url><loc>${origin}/</loc></url></urlset>\n`);
  const preview = env.CONTEXT && env.CONTEXT !== 'production';
  await writeFile(new URL('robots.txt', output),
    preview ? 'User-agent: *\nDisallow: /\n' : `User-agent: *\nAllow: /\nSitemap: ${origin}/sitemap.xml\n`);
}

if (process.argv[1] && pathToFileURL(process.argv[1]).href === import.meta.url) {
  await build(new URL('../dist/', import.meta.url));
}
