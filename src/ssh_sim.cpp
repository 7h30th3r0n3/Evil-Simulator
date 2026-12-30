// Replaces ssh_backend.cpp: same interface, talking to a pretend Linux box.
#include <modules/net/ssh_backend.h>
#include "rt.h"
#include <deque>
#include <string>
namespace evil { namespace sshbe {
static int s_phase = IDLE; static std::deque<char> s_out; static std::string s_line, s_cwd = "/home/pi", s_user, s_host; static unsigned s_gen = 0;
static void out(const std::string& s) { for (char c : s) { if (c == '\n') s_out.push_back('\r'); s_out.push_back(c); } }
static void prompt() { out(s_user + "@raspberrypi:" + (s_cwd == "/home/pi" ? "~" : s_cwd) + "$ "); }
void start(const char* h, const char* u, const char*, int) { s_phase = CONNECTING; s_host = h; s_user = u && *u ? u : "pi"; s_out.clear(); s_line.clear(); unsigned g = ++s_gen; simAfter(1400, [g] { if (g != s_gen) return; s_phase = READY; out("Linux raspberrypi 6.6.31-v8+ aarch64\nLast login: Tue Dec 30 09:14:02 from 192.168.1.42\n"); prompt(); }); }
void stop() { s_gen++; s_phase = CLOSED; } int phase() { return s_phase; } const char* err() { return ""; }
int popOut() { if (s_out.empty()) return -1; char c = s_out.front(); s_out.pop_front(); return (uint8_t)c; }
static void run(const std::string& l) {
  auto is = [&](const char* p) { return l.rfind(p, 0) == 0; };
  if (l == "ls") out("backup.sh  config  notes.txt  www\n"); else if (is("ls -l")) out("total 16\n-rwxr-xr-x 1 pi pi  412 Nov  3 11:20 backup.sh\ndrwxr-xr-x 2 pi pi 4096 Dec  1 08:02 config\n-rw-r--r-- 1 pi pi   96 Dec 12 19:44 notes.txt\ndrwxr-xr-x 3 pi pi 4096 Oct 28 16:31 www\n");
  else if (l == "id") out("uid=1000(" + s_user + ") gid=1000(" + s_user + ") groups=1000(" + s_user + "),27(sudo)\n"); else if (l == "whoami") out(s_user + "\n"); else if (l == "pwd") out(s_cwd + "\n"); else if (is("uname")) out("Linux raspberrypi 6.6.31-v8+ aarch64 GNU/Linux\n"); else if (l == "hostname") out("raspberrypi\n");
  else if (l == "cat notes.txt") out("- change default password\n- update the camera firmware\n- FLAG{y0u_f0und_the_simulat0r}\n"); else if (l == "cat backup.sh") out("#!/bin/sh\nrsync -a ~/www nas-lab:/volume1/backup\n"); else if (l == "uptime") out(" 14:02:11 up 12 days,  3:41,  1 user,  load average: 0.08, 0.05, 0.01\n");
  else if (is("ip a") || l == "ifconfig") out("eth0: <BROADCAST,MULTICAST,UP>\n    inet 192.168.1.50/24 brd 192.168.1.255\n"); else if (is("cd")) { s_cwd = l.size() > 3 ? (l[3] == '/' ? l.substr(3) : "/home/pi/" + l.substr(3)) : "/home/pi"; } else if (is("echo ")) out(l.substr(5) + "\n"); else if (l == "help") out("This is a simulated host. Try: ls, id, uname -a, cat notes.txt, ip a, uptime, exit\n");
  else if (l == "exit" || l == "logout") { out("logout\n"); s_phase = CLOSED; return; } else if (!l.empty()) out("-bash: " + l.substr(0, l.find(' ')) + ": command not found\n");
}
void pushKey(char c) { if (s_phase != READY) return; if (c == '\r' || c == '\n') { out("\n"); std::string l = s_line; s_line.clear(); run(l); if (s_phase == READY) prompt(); } else if (c == 127 || c == 8) { if (!s_line.empty()) { s_line.pop_back(); out("\b \b"); } } else if (c == 3) { s_line.clear(); out("^C\n"); prompt(); } else if (c >= 32) { s_line += c; s_out.push_back(c); } }
} }
