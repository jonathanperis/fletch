import type { APIRoute } from 'astro';
import apiData from '../data/api-index.json';

export const GET: APIRoute = () => {
  const quickSyms = apiData.packages.flatMap((pkg) =>
    pkg.modules.flatMap((mod) =>
      mod.symbols
        .filter((s) => ['struct', 'enum', 'service', 'layer'].includes(s.kind))
        .map((s) => ({
          pkg: pkg.name,
          name: s.name,
          kind: s.kind,
          anchor: s.anchor,
          file: mod.file,
          doc: s.doc.slice(0, 120),
        })),
    ),
  );

  return new Response(JSON.stringify(quickSyms), {
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
  });
};
