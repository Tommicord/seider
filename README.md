# Seider - The security gate for AI-written code.

AI agents write code that looks right, passes tests, and ships. They also leave hardcoded secrets, tables without access rules, injection and XSS, and hallucinated dependencies — and they can quietly weaken the checks meant to catch all of it: adding suppressions, deleting tests, editing CI, loosening config. Existing scanners look at the final code. None of them prove the gate actually ran, or that the agent didn't turn it off.

seider closes that gap. It detects the security flaws agents ship, notices when the guardrails around them are weakened, and signs a receipt for what was checked — so "CI was green" becomes something you can verify instead of something an agent claims. It runs in your CLI, your CI, and as an MCP tool, and it is local-first: your code never leaves your machine.

## Status

Design phase. No code is implemented yet; the design documents describe the intended product, not a release.

## Why Seider?

1. **Catches what agents actually get wrong.** Hardcoded secrets, missing access rules, injection and XSS, slopsquatted dependencies — found by combining semantic checks with adapters to the best existing engines, instead of rebuilding another regex scanner.
2. **Audits the auditor.** The agent that wrote the code is the same agent that can silence the scanner. Seider detects weakened guardrails — new suppressions, deleted tests, edited CI, loosened config, removed controls — because the author of the code cannot be the one who certifies it.
3. **Gives you proof, not advice.** Every result is a signed, diff-scoped receipt: this commit, this check, this outcome. Something a client or auditor can verify, and something the agent cannot edit away.
4. **Free, local, and inspectable.** Apache-2.0, no code upload, self-hostable, one command to start. A gate you can read is a gate you can trust.

**The pain it solves:** agents ship plausible code that passes CI while leaving security holes and quietly weakening the checks that were supposed to catch them. Scanners see the final state, not the tampering; review is too thin to catch either; and teams cannot prove to a client or auditor what actually ran. Seider makes the security posture of agent-written code visible, verifiable, and hard to fake.

## License

Seider is licensed under the [Apache License 2.0](LICENSE).

Copyright 2026 Tommicord.

Contributions are accepted under the same license. Unless you explicitly state otherwise, any change you submit is understood to be under the terms of the Apache License 2.0, without additional terms or conditions.