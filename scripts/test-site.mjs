import assert from 'node:assert/strict';
import { access, mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { pathToFileURL } from 'node:url';
import { build } from './build-site.mjs';
import { libraries, normalize } from './catalog.mjs';

test('agrupamento e deduplicação do catálogo em quatro escalas', () => {
  for (const size of [100, 1000, 5000, 10000]) {
    const rows = Array.from({length:size}, (_, i) => ({
      title_id: ('PS' + i).padEnd(9, 'X'), name: 'Título ' + i,
      source_url: 'https://ps3.world/homebrew-games',
      download_url: 'https://dl.ps3.world/homebrewgames/x.pkg',
    }));
    assert.equal(libraries([...rows, rows[0]])[0].count, size);
  }
  assert.equal(normalize('AÇÃO'), 'acao');
  assert.throws(() => libraries([{source_url:'https://ps3.world/',download_url:'https://example.com/x.pkg'}]));
});

test('site, links internos, recursos, SEO, 404 e robots', async () => {
  const dir = await mkdtemp(join(tmpdir(), 'ps3boladao-'));
  const output = pathToFileURL(dir + '/');
  try {
    await build(output, {SITE_ORIGIN: 'https://ps3boladao.netlify.app'});
    const html = await readFile(new URL('index.html', output), 'utf8');
    const ids = [...html.matchAll(/\bid="([^"]+)"/g)].map(m => m[1]);
    assert.equal(new Set(ids).size, ids.length);
    for (const [ , target ] of html.matchAll(/href="#([^"]+)"/g)) assert.ok(ids.includes(target), target);
    for (const [ , asset ] of html.matchAll(/(?:href|src)="\/(assets\/[^"]+)"/g)) await access(new URL(asset, output));
    const stylesheet = html.match(/href="\/(assets\/site\.[a-f0-9]{12}\.css)"/)?.[1];
    assert.ok(stylesheet, 'folha de estilos de produção com hash');
    const css = await readFile(new URL(stylesheet, output), 'utf8');
    assert.match(css, /url\("\/assets\/fundo-ps3\.webp"\)/);
    for (const [ , asset ] of css.matchAll(/url\("\/(assets\/[^"]+)"\)/g)) {
      await access(new URL(asset, output));
    }
    const photo = await readFile(new URL('assets/fundo-ps3.webp', output));
    assert.equal(photo.toString('ascii', 0, 4), 'RIFF');
    assert.equal(photo.toString('ascii', 8, 12), 'WEBP');
    assert.match(html, /lang="pt-BR"/);
    assert.match(html, /rel="canonical" href="https:\/\/ps3boladao\.netlify\.app\//);
    assert.match(html, /aguardam homologação/);
    const release = JSON.parse(await readFile(new URL('../site/release.json', import.meta.url), 'utf8'));
    if (release.public) {
      for (const name of [release.pkg, release.zip])
        assert.ok(html.includes((release.direct ? '/assets/downloads/' : '/releases/download/' + release.tag + '/') + name));
      assert.ok(html.includes(release.sha256));
    }
    assert.doesNotMatch(html, /__[A-Z]+__/);
    assert.doesNotMatch(html, /<script(?! type="application\/ld\+json"| id="catalogo-script")/);
    for (const [, path] of html.matchAll(/href="\/(bibliotecas\/[a-z-]+\.json)"/g)) {
      const library = JSON.parse(await readFile(new URL(path, output), 'utf8'));
      assert.equal(library.schema, 1);
      assert.ok(library.items.length);
    }
    const schema = html.match(/<script type="application\/ld\+json">(.+)<\/script>/)[1];
    assert.equal(JSON.parse(schema).operatingSystem, 'PlayStation 3');
    const notFound = await readFile(new URL('404.html', output), 'utf8');
    assert.match(notFound, /noindex/);
    assert.ok(notFound.includes('/' + stylesheet));
    assert.match(await readFile(new URL('robots.txt', output), 'utf8'), /Sitemap:/);
    assert.match(await readFile(new URL('sitemap.xml', output), 'utf8'), /<loc>https:\/\/ps3boladao\.netlify\.app\//);
    await build(output, {CONTEXT: 'deploy-preview'});
    assert.match(await readFile(new URL('robots.txt', output), 'utf8'), /Disallow: \//);
    await assert.rejects(build(output, {SITE_ORIGIN: 'https://site.netlify.app/path'}));
  } finally {
    await rm(dir, {recursive: true});
  }
});

test('Brewology v2: só releases de autor com hash e nomes únicos', () => {
  const a = {id:'a',title_id:'AAA000001',name:'Órbita', source_url:'https://store.brewology.com/ps3/orbita/',download_url:'https://github.com/author/repo/releases/download/v1/orbita.pkg',sha256:'a'.repeat(64)};
  assert.equal(libraries([a,{...a,id:'b',title_id:'AAA000002',name:'Orbita'}])[0].count,1);
  assert.throws(()=>libraries([{...a,sha256:null}]));
  assert.throws(()=>libraries([{...a,download_url:'https://github.com/author/repo/raw/main/orbita.pkg'}]));
});
