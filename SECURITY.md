# Security policy

dag2drawio reads source files and writes a diagram. It does not execute the
code it reads, and it makes no network connections.

## Report a vulnerability

Do not open a public issue for a security problem. Use
[GitHub private vulnerability reporting](https://github.com/Siyavush3/dag2drawio/security/advisories/new).
Include the input file that causes the problem, if you can.

Examples of problems we want to know about:

- An input file that makes the tool crash, hang or use very much memory.
- An input file that makes the tool write outside the chosen output file.
- Generated diagrams that can run script code when opened in draw.io.

Only the latest release gets security fixes.
