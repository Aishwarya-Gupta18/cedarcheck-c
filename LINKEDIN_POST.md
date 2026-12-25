# LinkedIn post draft

I built **CedarCheck**, a small C program that checks C source code for a few common risky patterns.

It flags calls like `gets()`, `strcpy()`, `sprintf()`, an unbounded `%s` in `scanf()`, non-literal `printf()` formats, and `system()`. Each finding includes a line number and a plain-language safer next step.

I made it as a local, no-dependency project to help newer C programmers notice these issues earlier. It is a focused pattern checker, not a full security audit, and I’d love feedback on what rules would make it more useful.

🔗 GitHub: **add your repository link here after uploading the project**

#CProgramming #CyberSecurity #OpenSource #StudentDeveloper
