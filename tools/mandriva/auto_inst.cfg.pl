#!/usr/bin/perl -cw
# Mandriva 2008.0 auto-install for the R300 x86 guest: KDE, development tools, Mesa 7.0.1
# with the r300 DRI driver, X, sshd, a serial console.  See tools/mandriva-install.sh.
$o = {
	'authentication' => { 'md5' => 1, 'shadow' => 1 },
	'autoExitInstall' => 1,
	'default_packages' => [
		'task-x11', 'grub', 'kernel-desktop586-latest', 'dhcp-client',
		'gcc', 'gcc-c++', 'make', 'binutils', 'glibc-devel', 'pkgconfig', 'tar', 'wget', 'vim-enhanced',
		'libmesagl1-devel', 'libmesaglu1-devel', 'libmesaglut3-devel', 'mesa-demos',
		'libx11_6-devel', 'libxorg-x11-devel', 'libdrm-devel',
		'zlib1-devel', 'libpng-devel', 'libjpeg62-devel',
		'openssh-server', 'openssh-clients', 'xterm',
		'task-kde',
	],
	'interactiveSteps' => [],
	'keyboard' => 'us',
	'locale' => { 'country' => 'US', 'lang' => 'en_US', 'langs' => { 'en_US' => 1 }, 'utf8' => 1 },
	'partitioning' => { 'auto_allocate' => 1, 'clearall' => 1, 'eraseBadPartitions' => 1 },
	'superuser' => { 'password' => 'root', 'realname' => 'root', 'shell' => '/bin/bash' },
	'timezone' => { 'UTC' => 1, 'timezone' => 'UTC' },
	'users' => [ { 'name' => 'user', 'password' => 'user', 'realname' => 'user', 'shell' => '/bin/bash' } ],
	'X' => { 'default_depth' => '24', 'resolution_wanted' => '1024x768', 'xdm' => 0 },
	'postInstall' => <<'EOS',
# text login at boot, a getty on the serial port, the kernel log on it, DHCP, sshd
sed -i 's/^id:5:initdefault:/id:3:initdefault:/' /etc/inittab
echo 'S0:2345:respawn:/sbin/agetty -L ttyS0 115200 vt100' >> /etc/inittab
sed -i '/^kernel /s/$/ console=tty0 console=ttyS0,115200/' /boot/grub/menu.lst
printf 'DEVICE=eth0\nBOOTPROTO=dhcp\nONBOOT=yes\n' > /etc/sysconfig/network-scripts/ifcfg-eth0
echo 'root:root' | chpasswd
chkconfig sshd on
update-alternatives --set gl_conf /etc/ld.so.conf.d/GL/standard.conf
ldconfig
sed -i '/^#*PermitRootLogin/d;/^#*PasswordAuthentication/d' /etc/ssh/sshd_config
printf 'PermitRootLogin yes\nPasswordAuthentication yes\n' >> /etc/ssh/sshd_config
echo auto-install-finished > /root/AUTO_INSTALL_DONE
EOS
};
