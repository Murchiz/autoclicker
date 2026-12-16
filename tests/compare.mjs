import { execFileSync } from 'node:child_process';
import { appendFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';

const dir = resolve(process.argv[2] ?? 'build/cmake-release');
const runs = Number(process.argv[3] ?? 3);
if (!Number.isInteger(runs) || runs < 1) throw Error('Expected a positive run count');

const samples = new Map();
const csv = [];
const order = ['performance_before', 'performance'];
for (let run = 1; run <= runs; run++) {
    for (const name of order) {
        console.log(`Run ${run}/${runs}: ${name}`);
        const output = execFileSync(resolve(dir, 'tests', `${name}.exe`), { encoding: 'utf8' });
        const [header, ...lines] = output.trim().split(/\r?\n/);
        if (!csv.length) csv.push(`run,revision,${header}`);
        const metrics = header.split(',').slice(1);
        for (const line of lines) {
            csv.push(`${run},${name},${line}`);
            const [scenario, ...values] = line.split(',');
            metrics.forEach((metric, i) => {
                const key = `${scenario}: ${metric}`;
                if (!samples.has(key)) samples.set(key, { performance_before: [], performance: [] });
                samples.get(key)[name].push(Number(values[i]));
            });
        }
    }
    order.reverse();
}
writeFileSync(resolve(dir, 'performance.csv'), csv.join('\n') + '\n');

function median(values) {
    values.sort((a, b) => a - b);
    return (values[Math.floor((runs - 1) / 2)] + values[Math.floor(runs / 2)]) / 2;
}

const summary = {};
for (const [key, values] of samples) {
    const before = median(values.performance_before);
    const after = median(values.performance);
    if (before || after)
        summary[key] = { before, after, change: before ? `${(100 * (after / before - 1)).toFixed(2)}%` : '-' };
}
console.table(summary);

const { GITHUB_STEP_SUMMARY, BENCHMARK_BASE, GITHUB_SHA } = process.env;
if (GITHUB_STEP_SUMMARY) {
    const revision = sha => sha?.slice(0, 7) ?? '';
    appendFileSync(GITHUB_STEP_SUMMARY, [
        '### Controller benchmarks (Release)',
        '',
        `Medians of ${runs} runs per revision on the same runner. Timing changes are informational.`,
        '',
        `| Scenario: metric | Baseline ${revision(BENCHMARK_BASE)} | Current ${revision(GITHUB_SHA)} | Change |`,
        '| --- | ---: | ---: | ---: |',
        ...Object.entries(summary).map(([key, { before, after, change }]) =>
            `| \`${key}\` | ${before} | ${after} | ${change} |`),
        '',
    ].join('\n'));
}
