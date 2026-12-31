# TurdPolish website

This is the static TurdPolish product site linked to the existing `turdpolish` Vercel project. The site has no frontend build step or runtime dependencies.

## Deploy to Vercel

Keep this directory as the Vercel project root. Run the website checks with `node --test website/tests/*.test.cjs` from the repository root before deploying. Production is served at `https://turdpolish.vercel.app`.

The website uses a flat SVG mark in `assets/dial-mark.svg`. On Windows, run `tools/update-website-screenshots.ps1` from the repository after changing the interface. It rebuilds and runs the UI test, then copies the current captures into `assets/`. Processor captures show the current console with a selected processor. The preset capture shows the preset chooser, two quick-switch slots, Session Audition, and processor controls. The main console capture uses synthetic test audio.

The journal entries live in `index.html` after the download section. Each entry has a date or status, a detailed description, and concrete feature notes. Update the posts as work ships or priorities change. The download API resolves the installer and VST3 ZIP from the latest published GitHub release. When release information is unavailable, the links lead to the release page.

## Public project metrics

Web Analytics must be enabled in the Vercel project. The HTML tracking script records production visits after deployment.

`/api/metrics` sums download counts for attached application files on published GitHub releases. These are file downloads, including repeat downloads and different files from the same person.

To show the last 30 days of visitors and page views, create a Vercel access token scoped as narrowly as possible to the owning team. Add it to the project's Production environment variables as `VERCEL_ANALYTICS_TOKEN`, then redeploy. Keep the token secret and never put it in client-side code. The function publishes only aggregate counts. Without the token, traffic metrics remain hidden.
