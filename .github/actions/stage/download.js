import { DefaultArtifactClient } from '@actions/artifact';

// Runs in a separate process so file handles leaked by failed download retries
// in @actions/artifact are released before the downloaded archive is extracted.
// Usage: download.js <artifact name> <path> [run id]. With a run id, the
// artifact comes from that run (resuming its build state; needs GITHUB_TOKEN
// with actions: read).
async function run() {
    const [artifactName, path, runId] = process.argv.slice(2);
    const artifact = new DefaultArtifactClient();
    const [owner, repo] = (process.env.GITHUB_REPOSITORY || '/').split('/');
    const findBy = runId ? {
        token: process.env.GITHUB_TOKEN,
        workflowRunId: Number(runId),
        repositoryOwner: owner,
        repositoryName: repo,
    } : undefined;
    const artifactInfo = await artifact.getArtifact(artifactName, {findBy});
    await artifact.downloadArtifact(artifactInfo.artifact.id, {path, findBy});
}

run().catch(err => {
    console.error(err);
    process.exit(1);
});
