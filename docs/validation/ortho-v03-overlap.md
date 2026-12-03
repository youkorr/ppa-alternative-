# Experimental two-tile pipeline overlap

Baseline: 3e528001eb67905eaf27e8c0a17d2446690aa27d. This branch changes only the two-tile paired drawing schedule, retaining the validated one-block (131200 bytes) policy. No additional tile allocation. Four-tile scheduling remains unchanged.

Previously the owner joined the helper before submitting either tile and waited for the later PPA ticket first at the start of the next pair. The candidate submits the owner's completed tile before joining, and alternates physical slots so the helper can begin on the earlier-submitted tile. Both readbacks occur before early output; logical output order remains unchanged. Tickets stay associated with physical buffers; the final fence remains mandatory. The new counters report early submissions and join wall time, not CPU utilization.

Compare `yaml/ortho-overlap-baseline.yaml` and `yaml/ortho-overlap-candidate.yaml` on the same board, ESPHome revision and network. Three minutes per variant. Use the measured full-screen windows (exclude warm-up), plus partial workloads and final idle. Compare FPS, per-core CPU, busy CPU time per frame, PPA wait, memory and integrity. The request cadence is 33ms, not forced FPS. A improvement is a hypothesis, not a measured result. The release candidate and existing PRs are not changed; timeout hardening still needs its separate validation.
