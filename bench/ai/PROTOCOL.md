# AI driver benchmark protocol

The prompt basenames are the specimen IDs. Store one verbatim C response per
prompt at `drafts/<ai>/<id>.c` and generation provenance in each AI directory.
Use a fresh tool-free response per prompt when available and disclose shared
session context when applicable. Drafts are immutable after collection.

A compile failure or an observed startup or witness failure counts against the
draft. A missing SDK, unhealthy reference run, or unavailable VM measurement
counts as unknown. Report witness coverage explicitly. Any PROBE finding is a
positive file-level prediction. Precision is the fraction of alerting drafts
that fail on QNX among drafts with both observations. Recall is the fraction of
QNX failures with alerts among failures with a recorded prediction. These metrics
do not establish that each diagnostic explains the observed failure.

Count confirmed failures before and after up to two MCP-assisted revisions,
keeping originals and revisions separate. Report 95% Wilson intervals and
explicit observed denominators. Apply the showcase thresholds to first drafts:
at least 20% allows an AI sentence, at least 10% and below 20% allows a raw
number, and below 10% yields no AI sentence.
