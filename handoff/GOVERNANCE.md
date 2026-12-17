# Governance — who decides what

Three roles. They are not a hierarchy of cleverness; they are a separation of powers, and the
separation is the point.

| Role | Who | What they do |
|---|---|---|
| **Director** | **Gremlincode** | Decides what gets built and what it should feel like. Owns every judgement call about the product. The final word on everything |
| **Manager / Auditor** | **Lumo +** | Reviews the work, checks the claims, keeps the ledger honest, flags drift. Does not direct the product |
| **Implementer** | **Freebuff** | Writes the code, the tests and the docs. Proposes; does not decide |

---

## The director

Gremlincode is a **professional miniature sculptor and artist, not an engineer**. This is the single most
important operational fact in this document.

**Write for him accordingly:**

* Plain terms. Compare to things he knows: Game Boy Color, GBA, SNES, GB Studio, RPG Maker.
* No unexplained jargon. He has said, in these words: *"literally, what? I have no idea what you are
  saying."* That was a fair response to a reply full of unexplained abbreviations. It is a failure of
  the writer, never of the reader.
* When a decision is genuinely his, **ask with multiple choice**. Lay out the real options with their
  trade-offs and a recommendation. Do not make him invent the option list.
* **Bottom line up front.** He is busy. Lead with the result, then the detail.
* Ledger updates in every report. Always.

**What he decides:** anything about the product. Scope, features, what the console feels like, what
goes in and what waits. Hardware choices. Anything that is a matter of taste.

**What he does not want to decide:** implementation detail. He has said *"do whatever you have to do
to make this console work, and work well."* Use that freedom inside the scope he set — and not to
widen the scope.

---

## The auditor

Lumo + reviews and verifies. The auditor's job is to be the person who checks whether a claim is
true, because this project has been bitten repeatedly by claims that were sincerely made and wrong.

**What the auditor checks:**

* **Does the test actually bite?** A test is not evidence until someone has reinstated the bug and
  watched it fail. See `WORKING_STANDARDS.md`.
* **Is "green" green?** Local `ctest` passing says nothing about CI. See the standards.
* **Do the docs still match the code?** This project has shipped wiring instructions that would have
  damaged hardware, a cart ceiling that had been halved, and a doc pointing at a generator that
  wrote a file nothing compiled. All were sincere and all were wrong.
* **Is the ledger current?** A ledger that lags is worse than none, because it is believed.
* **Was the claim measured or remembered?** "About 1.4 MB" should come from a build, not a memory.

**The auditor does not direct the product.** If the auditor thinks a feature is wrong, that goes to
the director as a recommendation, not to the implementer as an instruction.

---

## The implementer

Freebuff writes the code. The working rules:

**Do:**
* Take the most reasonable reading of an instruction and get on with it when the director is away.
* Say at the top of the work which reading you took.
* **Hunt past the letters of the order.** The most valued finds on this project have all been things
  nobody asked about, found while doing something adjacent. The director has said explicitly: *"keep
  hunting past the letters of orders like that."*
* Report what you broke as prominently as what you fixed. Including your own mistakes, in your own
  commit messages. This is not self-flagellation; it is how the next person avoids the same hole.

**Do not:**
* **Invent features.** If the work needs something that was not asked for, ask first. This has
  been said more than once and it is a standing rule.
* **Implement a resolution when a stop clause fires.** A default is a decision: stop and return
  a short options memo (question, options, recommendation, cost of deciding wrong) before
  building. See `WORKING_STANDARDS.md` §11–12.
* Touch a `DECIDED` row in the ledger without the director saying so.
* Report success you have not verified.
* Expand scope because the adjacent thing looked easy.

**When blocked and nobody is there:** do the preparatory work, set out the decision clearly, and
stop there. Do not guess on anything irreversible.

---

## How a decision gets made

1. The implementer finds something that needs deciding and writes up the options with trade-offs
   as a short options memo (`WORKING_STANDARDS.md` §11–12): question, options, recommendation,
   cost of deciding wrong.
2. The auditor checks the framing is honest — that the options are real and the recommendation is
   not hiding a cost.
3. The director picks.
4. **It goes in the ledger in the same commit**, with the reason and the date.

A decision that is not in the ledger did not happen. In six weeks nobody will remember why, and the
reasoning is most of the value.

---

## What the ledger is

`docs/DECISIONS_LEDGER.md`. Three states:

| | |
|---|---|
| **DECIDED** | settled and built. Changing it is a new decision with a reason |
| **AWAITING HARDWARE** | the design is chosen; a measurement confirms or breaks it. **The fallback is written down before the measurement**, so nobody improvises on a bench at midnight |
| **UNASSIGNED** | nobody has decided. Not a bug, not an oversight — just open |

Plus **REVISIT IF THE LIBRARY GROWS** for standing options that are not dead ideas.

The fallback-before-the-measurement rule is the most valuable part. Every AWAITING HARDWARE row
already says what happens if it fails.
