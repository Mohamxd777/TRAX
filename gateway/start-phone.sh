#!/usr/bin/env bash
set -euo pipefail

fail() { printf '%s\n' "$*" >&2; exit 1; }

[[ $# == 2 ]] || fail 'Usage: bash gateway/start-phone.sh https://your-ngrok-domain TRAX_IP'
site_origin=${1%/}
robot_ip=$2
agent=${TRAX_NGROK_PATH:-ngrok}
for dependency in node curl "$agent"; do
  command -v "$dependency" >/dev/null || fail "Missing executable: $dependency"
done

if [[ -n ${PREFIX:-} && -r $PREFIX/etc/tls/cert.pem ]]; then
  export SSL_CERT_FILE=${SSL_CERT_FILE:-$PREFIX/etc/tls/cert.pem}
fi

site_host=$(node --input-type=module -e '
  import { isIPv4 } from "node:net";
  const [siteOrigin, robotIP] = process.argv.slice(1);
  const url = URL.parse(siteOrigin);
  if (!url || url.origin !== siteOrigin || url.protocol !== "https:" ||
      !/\.(ngrok-free\.(app|dev)|ngrok\.app|ngrok\.io)$/.test(url.host)) {
    throw new Error("Enter the assigned ngrok HTTPS origin.");
  }
  if (!isIPv4(robotIP) || !/^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(robotIP)) {
    throw new Error("Enter the private IPv4 address of TRAX.");
  }
  console.log(url.host);
' "$site_origin" "$robot_ip")

if status=$(curl --noproxy '*' -fsS --max-time 4 "http://$robot_ip/api/status" 2>/dev/null); then
  printf '%s' "$status" | node -e '
    const status = JSON.parse(require("node:fs").readFileSync(0, "utf8"));
    if (status.ip !== process.argv[1] || status.version < 82 || !status.carPoseLink) {
      throw new Error("Use the address of TRAX running firmware v82 or newer.");
    }
  ' "$robot_ip"
else
  printf 'TRAX is unreachable at %s. The sign-in page can start while TRAX reconnects.\n' "$robot_ip"
fi

unset NGROK_AUTHTOKEN TRAX_GATEWAY_PASSWORD
IFS= read -r -s -p 'ngrok agent token: ' agent_token
printf '\n'
[[ -n $agent_token ]] || fail 'Enter an ngrok token with tunnel:start permission.'
IFS= read -r -s -p 'TRAX site password: ' site_password
printf '\n'
[[ ${#site_password} -ge 14 ]] || fail 'Use a TRAX site password of at least 14 characters.'

gateway_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
config=$(mktemp)
gateway_pid=''
tunnel_pid=''
cleanup() {
  if [[ -n $tunnel_pid ]]; then kill "$tunnel_pid" 2>/dev/null || true; fi
  if [[ -n $gateway_pid ]]; then kill "$gateway_pid" 2>/dev/null || true; fi
  rm -f -- "$config"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
printf 'version: "3"\nagent:\n  web_addr: false\n' > "$config"

TRAX_SITE_ORIGIN="$site_origin" TRAX_ROBOT_IP="$robot_ip" TRAX_GATEWAY_PASSWORD="$site_password" \
  TRAX_GATEWAY_PORT=3080 node "$gateway_dir/gateway.mjs" &
gateway_pid=$!
unset site_password

ready=''
for ((attempt = 0; attempt < 12; attempt++)); do
  kill -0 "$gateway_pid" 2>/dev/null || fail 'The TRAX gateway stopped during startup.'
  ready=$(curl --noproxy '*' -sS --max-time 2 -o /dev/null -w '%{http_code}' \
    -H "Host: $site_host" 'http://127.0.0.1:3080/api/status' 2>/dev/null) || ready=''
  [[ $ready != 401 ]] || break
  sleep 0.25
done
[[ $ready == 401 ]] || fail 'Could not verify the local TRAX sign-in requirement.'

NGROK_AUTHTOKEN="$agent_token" "$agent" http 'http://127.0.0.1:3080' "--url=$site_origin" \
  --config "$config" --inspect=false --log=stdout --log-level=warn \
  > >(sed -nE 's/.*(ERR_NGROK_[0-9]+).*/ngrok reported \1/p' >&2) 2>&1 &
tunnel_pid=$!
unset agent_token

for ((attempt = 0; attempt < 12; attempt++)); do
  kill -0 "$tunnel_pid" 2>/dev/null || fail 'ngrok stopped before opening the TRAX site.'
  reply=$(curl -sS --max-time 4 -w '\n%{http_code}' -H 'ngrok-skip-browser-warning: trax-setup' \
    -H 'Accept: application/json' "$site_origin/api/status" 2>/dev/null) || reply=''
  if [[ $reply == *'Sign in to TRAX'*$'\n401' ]]; then
    printf 'TRAX is online at %s\nKeep this session running. Ctrl+C stops it.\n' "$site_origin"
    wait -n "$gateway_pid" "$tunnel_pid"
    exit
  fi
  sleep 0.65
done
fail 'Could not verify that the public TRAX site requires sign-in.'
