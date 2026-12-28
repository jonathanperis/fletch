import type { APIRoute } from 'astro';
import { DOCS_NAV, PROVED_KERNELS, WASM_DEMOS } from '../data/fletch';
import apiData from '../data/api-index.json';
import apiSearch from '../data/api-search.json';
import { withBase } from '../lib/url';

export const GET: APIRoute = () => {
  const items = [
    ...DOCS_NAV.map((d) => ({
      kind: 'doc' as const,
      title: d.title,
      sub: d.shortDesc,
      href: withBase(d.slug ? `/docs/${d.slug}/` : '/docs/'),
      tag: d.section,
    })),
    ...apiData.packages.map((p) => ({
      kind: 'pkg' as const,
      title: p.name,
      sub: `${p.title} · ${p.libLoc.toLocaleString('en-US')} LOC · ${p.symbolCount} pub syms`,
      href: withBase(`/api/${p.name}/`),
      tag: p.tier === 'pure' ? 'Pure Package' : 'Backend Package',
    })),
    ...WASM_DEMOS.map((d) => ({
      kind: 'demo' as const,
      title: d.title,
      sub: d.summary,
      href: withBase(`/demos/?demo=${d.id}`),
      tag: `Wasm32 · ${d.sizeLabel}`,
    })),
    ...PROVED_KERNELS.map((k) => ({
      kind: 'kernel' as const,
      title: k.fn,
      sub: `${k.module} · ${k.note} · ${k.proved} proved, 0 checked`,
      href: withBase('/docs/verification/'),
      tag: 'Proved Kernel',
    })),
    ...apiSearch.map((s) => ({
      kind: 'api' as const,
      title: s.name,
      sub: `${s.pkg}/${s.file}${s.doc ? ` · ${s.doc}` : ''}`,
      href: withBase(`/api/${s.pkg}/#${s.anchor}`),
      tag: `API · ${s.kind}`,
    })),
  ];

  return new Response(JSON.stringify(items), {
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
  });
};
