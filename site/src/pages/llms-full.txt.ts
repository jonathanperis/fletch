import type { APIRoute } from 'astro';
import { getCollection } from 'astro:content';
import { BACKEND_TARGETS, PROVED_KERNELS, SITE_META, WASM_DEMOS } from '../data/fletch';
import apiData from '../data/api-index.json';

export const GET: APIRoute = async () => {
  const docs = (await getCollection('docs')).sort((a, b) => a.data.order - b.data.order);
  const purePkgs = apiData.packages.filter((p) => p.tier === 'pure');
  const totalPureLoc = purePkgs.reduce((acc, p) => acc + p.libLoc, 0);
  const totalPureSyms = purePkgs.reduce((acc, p) => acc + p.symbolCount, 0);

  const header = `# Fletch — Complete Documentation Reference

> Native 2D/3D game and graphics engine written in Blood ${SITE_META.bloodVersion}. Acyclic ${purePkgs.length}-package pure DAG (${totalPureLoc.toLocaleString('en-US')} lib LOC, ${totalPureSyms} pub symbols, caps: []), embedded Source-inspired collision, zero-import Wasm32 WebGPU/WebGL2, 7 targets, and ${PROVED_KERNELS.length} statically proved zero-bounds-check kernels.

Release: ${SITE_META.version} (${SITE_META.releasesUrl})
Site: ${SITE_META.siteUrl}
Repository: ${SITE_META.repoUrl}
Author: ${SITE_META.authorName} (${SITE_META.authorUrl})
Pinned toolchain: Blood ${SITE_META.bloodVersion}
Snapshot: ${SITE_META.testCount}/${SITE_META.testCount} Linux tests, ${SITE_META.propertyCount}/${SITE_META.propertyCount} std.Tape properties (seeds 0:64), ${PROVED_KERNELS.length}/${PROVED_KERNELS.length} strict --prove kernels (0 checked), ${purePkgs.length} pure caps:[] packages (validated in production by Super Mango Whimsy), 0 Wasm32 imports.

## Wasm32 Artifacts (--release --opt z, ThinLTO)

${WASM_DEMOS.map((d) => `- ${d.wasm.replace('/wasm/', '')}: ${d.bytes} (0 imports) — ${d.title}`).join('\n')}

## ${apiData.packages.length} Packages (${purePkgs.length} Pure + ${apiData.packages.length - purePkgs.length} Backends)

${apiData.packages
  .map(
    (p) =>
      `- ${p.name} (${p.tier}, ${p.libLoc.toLocaleString('en-US')} LOC, ${p.symbolCount} pub syms, deps: [${p.deps.map((d) => d.name).join(', ')}]): ${p.tagline}`,
  )
  .join('\n')}

## Hardware Backends

${BACKEND_TARGETS.map((t) => `- ${t.pkg} (${t.platform}): ${t.gpu} | ${t.audio} | ${t.input} | CI: ${t.ci}`).join('\n')}

## All ${PROVED_KERNELS.length} Statically Proved Kernels (0 checked)

${PROVED_KERNELS.map((k) => `- ${k.fn} (${k.module}): ${k.proved}/0 — ${k.note}`).join('\n')}
`;

  const body = docs
    .map((entry) => {
      const slug = entry.id === 'getting-started' ? 'docs/' : `docs/${entry.id}/`;
      return `\n---\n\n# ${entry.data.title}\n\nURL: ${SITE_META.siteUrl}${slug}\nSection: ${entry.data.section}\n\n${entry.body?.trim() ?? ''}\n`;
    })
    .join('\n');

  return new Response(`${header}${body}`, {
    headers: { 'Content-Type': 'text/plain; charset=utf-8' },
  });
};
