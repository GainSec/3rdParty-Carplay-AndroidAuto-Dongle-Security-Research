#!/bin/sh
LY_BOOT_MODE=$1
LY_DEBUG_MODE=$2

check_udisk.sh


if [ $LY_BOOT_MODE == 'adb' ];then
	export WORKDIR=/mnt/UDISK/app
elif [ $LY_BOOT_MODE == 'update' ];then
	if [ -L /dev/by-name/backup ];then
		export WORKDIR=/mnt/backup/app
	else
		echo "update mode force exit"
		return
	fi
else
	export WORKDIR=/mnt/customer/app
fi

echo "WORKDIR=$WORKDIR"

echo "touch ly_no_hugps"
touch /tmp/ly_no_hugps

mkdir -p /tmp/app
cp -fr $WORKDIR/libdns_sd.so /tmp/app/
cp -fr $WORKDIR/liblog.so /tmp/app/
cp -fr $WORKDIR/liblylinkpcm.so /tmp/app/
cp -fr $WORKDIR/librcarplay.so /tmp/app/
cp -fr $WORKDIR/libriap2.so /tmp/app/

cp -fr $WORKDIR/liblyx264.so /tmp/app/
cp -fr $WORKDIR/libx264.so.159 /tmp/app/
cp -fr $WORKDIR/my.ttf /tmp/app/
cp -fr $WORKDIR/logo /tmp/app/
cp -fr $WORKDIR/rcpservice /tmp/app/rcpservice


export LD_LIBRARY_PATH=/tmp/app:$WORKDIR:$LD_LIBRARY_PATH
export PATH=/tmp/app:$WORKDIR:$PATH
#export LY_PLATFORM=v831
#export LY_MFI_I2C_BUS=2







if [ "$WIFI_MODULE" == "8821cs" ];then
	$WORKDIR/blink.sh ${LY_BOOT_MODE} ${LY_DEBUG_MODE} &
fi


echo "5242880">/proc/sys/net/core/rmem_max
echo "5242880">/proc/sys/net/core/wmem_max

# lo up
ifconfig lo up


#echo "setusbconfig"
if [ -e /bin/setusbconfig ];then
	/bin/setusbconfig none
fi

echo " run mdnsd"
logwrapper mdnsd &

echo " run ly_testcp"
logwrapper ly_testcp &

echo " run rcpservice"


if [ -f /tmp/app/rcpservice ];then
nice -n -9 /tmp/app/rcpservice &
else
nice -n -9 $WORKDIR/rcpservice &
fi

$WORKDIR/lyUpdate.sh $WORKDIR &

led_test.sh &


$WORKDIR/lyLoadModule.sh $LY_BOOT_MODE &

sleep 2
myFile="/tmp/lyrcpok"
# while [ ! -f "$myFile" ]
# do
# 	sleep 0.1
# done

echo " run lylinkapp"
nice -n -15 $WORKDIR/lylinkapp wifi=smartLinkBox iap=smartLinkBox rcp=smartLinkBox &


echo 3 > /proc/sys/vm/drop_caches


