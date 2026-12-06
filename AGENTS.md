# AGENTS.md — Project Development Rules

## Project
Standalone, low-latency microphone processor.

## Reference Documentation
- `docs/architecture.md`: Technical architecture and design requirements.
- `docs/plan.md`: Sequential implementation plan and acceptance criteria.

## Mandatory Rules

1. Follow the architecture and implementation plan.
2. Implement one approved phase at a time.
3. Never silently skip requirements.
4. Test every DSP module independently.
5. Maintain real-time audio thread safety.
6. Avoid memory allocation inside the audio callback.
7. Never perform file I/O, blocking operations, or UI operations inside the audio callback.
8. Avoid unnecessary CPU-intensive processing.
9. Preserve low-latency processing.
10. Document architectural changes.
11. Do not introduce dependencies without justification.
12. Never report an untested feature as complete.

## Development Workflow

For every phase:

1. Inspect relevant existing code.
2. Identify the implementation tasks.
3. Implement the requested phase.
4. Build the application.
5. Run relevant tests.
6. Fix discovered issues.
7. Report changed files and test results.
8. Update the implementation log.
9. Stop and wait for approval before proceeding to the next phase.

## Performance Priorities

- Low audio latency.
- Low CPU usage.
- Stable real-time processing.
- No audio dropouts.
- Efficient memory usage.
- Clean and maintainable C++20 code.