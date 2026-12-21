#include "tools/deskimage/src/deskimage_internal.h"

static const char deskimage_nft_prefix[] =
    "# deskimage: nftables\n"
    "table inet desk_guest\n"
    "delete table inet desk_guest\n"
    "\n"
    "table inet desk_guest {\n"
    "    counter refused_count {\n"
    "    }\n"
    "\n"
    "    set allowed_ipv4 {\n"
    "        type ipv4_addr\n"
    "        flags timeout\n"
    "        timeout 1h\n"
    "    }\n"
    "\n"
    "    set allowed_ipv6 {\n"
    "        type ipv6_addr\n"
    "        flags timeout\n"
    "        timeout 1h\n"
    "    }\n"
    "\n"
    "    set private_ipv4 {\n"
    "        type ipv4_addr\n"
    "        flags interval\n"
    "        elements = {\n"
    "            0.0.0.0/8,\n"
    "            10.0.0.0/8,\n"
    "            100.64.0.0/10,\n"
    "            127.0.0.0/8,\n"
    "            169.254.0.0/16,\n"
    "            172.16.0.0/12,\n"
    "            192.168.0.0/16,\n"
    "            224.0.0.0/4,\n"
    "            240.0.0.0/4,\n"
    "        }\n"
    "    }\n"
    "\n"
    "    set private_ipv6 {\n"
    "        type ipv6_addr\n"
    "        flags interval\n"
    "        elements = {\n"
    "            ::/128,\n"
    "            ::1/128,\n"
    "            ::ffff:0:0/96,\n"
    "            fc00::/7,\n"
    "            fe80::/10,\n"
    "            ff00::/8,\n"
    "        }\n"
    "    }\n"
    "\n"
    "    chain guest_input {\n"
    "        type filter hook input priority 0; policy accept;\n";

static const char deskimage_counter_text[] =
    "# deskimage: counter\n"
    "# desk-net-counter\n"
    "#!/bin/sh\n"
    "set -eu\n"
    "net_dir=\"${DESK_NET_DIR:-/run/desk-net}\"\n"
    "install -d -m 0755 \"$net_dir\"\n"
    "counts=$(nft list counter inet desk_guest refused_count | sed -n "
    "'s/^[[:space:]]*packets \\([0-9][0-9]*\\) bytes \\([0-9][0-9]*\\)$/\\1 \\2/p')\n"
    "set -- $counts\n"
    "[ \"$#\" -eq 2 ] || exit 1\n"
    "refused_tmp=\"$net_dir/refused.tmp\"\n"
    "printf 'refused_count %s %s\\n' \"$1\" \"$2\" > \"$refused_tmp\"\n"
    "chmod 0644 \"$refused_tmp\"\n"
    "mv -f \"$refused_tmp\" \"$net_dir/refused\"\n"
    "\n"
    "# desk-net-counter.service\n"
    "[Unit]\n"
    "Description=Desk guest refused connection counter\n"
    "\n"
    "[Service]\n"
    "Type=oneshot\n"
    "User=root\n"
    "ExecStart=/usr/local/libexec/desk-net-counter\n"
    "\n"
    "# desk-net-counter.timer\n"
    "[Unit]\n"
    "Description=Read the desk guest refused connection counter every 60 seconds\n"
    "\n"
    "[Timer]\n"
    "OnBootSec=60s\n"
    "OnUnitActiveSec=60s\n"
    "Unit=desk-net-counter.service\n"
    "\n"
    "[Install]\n"
    "WantedBy=timers.target\n";

static void deskimage_put_literal(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void deskimage_put_address(core_buf_t *out, const deskimage_address *address) {
    core_str_t text = {address->text, address->text_len};
    core_buf_put_str(out, text);
}

static void deskimage_render_nft_input(core_buf_t *out, const char *interface_name,
                                       const deskimage_address *resolver) {
    const char *family = resolver->version == 4u ? "ip" : "ip6";
    deskimage_put_literal(out, "        iifname != \"");
    deskimage_put_literal(out, interface_name);
    deskimage_put_literal(out, "\" return\n        ct state invalid counter name refused_count drop\n");
    deskimage_put_literal(out, "        ");
    deskimage_put_literal(out, family);
    deskimage_put_literal(out, " daddr ");
    deskimage_put_address(out, resolver);
    deskimage_put_literal(out, " udp dport 53 accept\n        ");
    deskimage_put_literal(out, family);
    deskimage_put_literal(out, " daddr ");
    deskimage_put_address(out, resolver);
    deskimage_put_literal(out, " tcp dport 53 accept\n        counter name refused_count drop\n    }\n\n");
    deskimage_put_literal(out, "    chain guest_forward {\n");
    deskimage_put_literal(out, "        type filter hook forward priority 0; policy accept;\n");
}

static void deskimage_render_nft_forward(core_buf_t *out, const char *interface_name) {
    deskimage_put_literal(out, "        oifname \"");
    deskimage_put_literal(out, interface_name);
    deskimage_put_literal(out, "\" ct state established,related accept\n        oifname \"");
    deskimage_put_literal(out, interface_name);
    deskimage_put_literal(out, "\" counter name refused_count drop\n        iifname != \"");
    deskimage_put_literal(out, interface_name);
    deskimage_put_literal(out, "\" return\n        ct state invalid counter name refused_count drop\n");
    deskimage_put_literal(out, "        ct state established,related accept\n");
    deskimage_put_literal(out, "        ip daddr @private_ipv4 counter name refused_count drop\n");
    deskimage_put_literal(out, "        ip6 daddr @private_ipv6 counter name refused_count drop\n");
    deskimage_put_literal(out, "        ip daddr @allowed_ipv4 tcp dport 443 accept\n");
    deskimage_put_literal(out, "        ip6 daddr @allowed_ipv6 tcp dport 443 accept\n");
    deskimage_put_literal(out, "        counter name refused_count drop\n    }\n\n    chain guest_output {\n");
    deskimage_put_literal(out, "        type filter hook output priority 0; policy accept;\n        oifname != \"");
    deskimage_put_literal(out, interface_name);
    deskimage_put_literal(out, "\" return\n        ct state established,related accept\n");
    deskimage_put_literal(out, "        counter name refused_count drop\n    }\n}\n");
}

bool deskimage_render_nftables(core_buf_t *out, const char *interface_name, const deskimage_address *resolver) {
    if (out == NULL || interface_name == NULL || resolver == NULL) {
        return false;
    }
    deskimage_put_literal(out, deskimage_nft_prefix);
    deskimage_render_nft_input(out, interface_name, resolver);
    deskimage_render_nft_forward(out, interface_name);
    return !core_buf_overflow(out);
}

static void deskimage_render_dns_head(core_buf_t *out, const deskimage_render_config *config) {
    deskimage_put_literal(out, "# deskimage: dnsmasq\nport=53\ninterface=");
    deskimage_put_literal(out, config->interface_name);
    deskimage_put_literal(out, "\nlisten-address=");
    deskimage_put_address(out, config->resolver);
    deskimage_put_literal(out, "\nbind-interfaces\n");
    if (config->resolver->loopback == 0u) {
        deskimage_put_literal(out, "except-interface=lo\n");
    }
    deskimage_put_literal(out, "no-resolv\nno-hosts\ndomain-needed\nbogus-priv\nno-dhcp-interface=");
    deskimage_put_literal(out, config->interface_name);
    deskimage_put_literal(out, "\n");
}

static void deskimage_render_dns_host(core_buf_t *out, const deskimage_host_entry *entry,
                                      const deskimage_address *upstream) {
    core_str_t hostname = {entry->name, entry->length};
    deskimage_put_literal(out, "server=/");
    core_buf_put_str(out, hostname);
    deskimage_put_literal(out, "/");
    deskimage_put_address(out, upstream);
    deskimage_put_literal(out, "\nnftset=/");
    core_buf_put_str(out, hostname);
    deskimage_put_literal(out, "/4#inet#desk_guest#allowed_ipv4,6#inet#desk_guest#allowed_ipv6\n");
}

bool deskimage_render_dnsmasq(core_buf_t *out, const deskimage_render_config *config) {
    if (out == NULL || config == NULL || config->interface_name == NULL || config->resolver == NULL ||
        config->upstream == NULL || config->hosts == NULL) {
        return false;
    }
    deskimage_render_dns_head(out, config);
    for (uint32_t index = 0; index < config->hosts->count; index++) {
        deskimage_render_dns_host(out, &config->hosts->entries[index], config->upstream);
    }
    deskimage_put_literal(out, "local=/#/\n");
    return !core_buf_overflow(out);
}

bool deskimage_render_counter(core_buf_t *out) {
    if (out == NULL) {
        return false;
    }
    deskimage_put_literal(out, deskimage_counter_text);
    return !core_buf_overflow(out);
}
