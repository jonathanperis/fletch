import type { APIRoute } from 'astro';
import { DOCS_NAV, PROVED_KERNELS, SITE_META, WASM_DEMOS } from '../data/fletch';
import apiData from '../data/api-index.json';

export const GET: APIRoute = () => {
  const purePkgs = apiData.packages.filter((p) => p.tier === 'pure');
  const totalPureSymbols = purePkgs.reduce((acc, p) => acc + p.symbolCount, 0);
  const body = `# Fletch

> Native 2D/3D game and graphics engine written in Blood ${SITE_META.bloodVersion}. Acyclic ${purePkgs.length}-package pure DAG (caps: []), embedded Source-inspired collision, zero-import Wasm32 WebGPU/WebGL2, 7 targets, and ${PROVED_KERNELS.length} statically proved zero-bounds-check kernels (${totalPureSymbols} pure pub symbols).

Canonical site: ${SITE_META.siteUrl}
Repository: ${SITE_META.repoUrl}
Releases: ${SITE_META.releasesUrl}
Author: ${SITE_META.authorName} (${SITE_META.authorUrl})
License: MIT OR Apache-2.0
Current release: ${SITE_META.version} (Blood ${SITE_META.bloodVersion})
Full docs (single file): ${SITE_META.siteUrl}llms-full.txt
API Reference: ${SITE_META.siteUrl}api/
Install (umbrella): \`blood pkg add github:jonathanperis/fletch@${SITE_META.version} --path pkg/fletch\`
Install (granular): \`blood pkg add github:jonathanperis/fletch@${SITE_META.version} --path pkg/fletch_audio\` (or \`fletch_physics2d\`, \`fletch_2d\`, \`fletch_ui\`, \`fletch_3d\`, \`fletch_vk\`, \`fletch_metal_core\`, \`fletch_physics3d\`, \`fletch_core\`)

## Documentation

${DOCS_NAV.map((d) => {
  const path = d.slug ? `docs/${d.slug}/` : 'docs/';
  return `- [${d.title}](${SITE_META.siteUrl}${path}): ${d.shortDesc}`;
}).join('\n')}

## Packages & API Reference

${apiData.packages
  .map(
    (p) =>
      `- [${p.name}](${SITE_META.siteUrl}api/${p.name}/) (${p.tier}, ${p.libLoc.toLocaleString('en-US')} LOC, ${p.symbolCount} pub symbols): ${p.tagline}`,
  )
  .join('\n')}

## Live Wasm32 Demos

${WASM_DEMOS.map((d) => `- [${d.title}](${SITE_META.siteUrl}demos/?demo=${d.id}) (${d.bytes}, 0 imports): ${d.summary}`).join('\n')}
`;

  return new Response(body, {
    headers: { 'Content-Type': 'text/plain; charset=utf-8' },
  });
};
