#!/system/bin/sh
# rootctl.sh - control the sukd root daemon via SPRD cmd_services
# usage: rootctl.sh {start|stop|status|allow <uid>|deny <uid>|list}
D=/data/local/tmp
ALLOW=$D/sukd.allow

fire() {
    setprop persist.sys.cmdservice.enable disable
    sleep 1
    setprop persist.sys.cmdservice.enable enable
    sleep 1
    $D/cmdc cmd_skt "$1" 1 0
}

case "$1" in
  start)
    fire "nohup $D/sukd >$D/sukd.log 2>&1 &"
    sleep 1
    ls -l /proc/net/unix >/dev/null 2>&1
    echo "sukd started (allow list: $ALLOW)"
    ;;
  stop)
    fire "pkill -f $D/sukd; true"
    echo "sukd stopped"
    ;;
  status)
    fire "pidof sukd; cat $ALLOW 2>/dev/null"
    ;;
  allow)
    [ -z "$2" ] && { echo "usage: rootctl.sh allow <uid>"; exit 1; }
    fire "echo $2 >> $ALLOW"
    echo "uid $2 allowed"
    ;;
  deny)
    [ -z "$2" ] && { echo "usage: rootctl.sh deny <uid>"; exit 1; }
    fire "grep -vx '$2' $ALLOW > $ALLOW.tmp; mv $ALLOW.tmp $ALLOW"
    echo "uid $2 removed"
    ;;
  list)
    fire "cat $ALLOW 2>/dev/null"
    ;;
  *)
    echo "usage: rootctl.sh {start|stop|status|allow <uid>|deny <uid>|list}"
    exit 1
    ;;
esac