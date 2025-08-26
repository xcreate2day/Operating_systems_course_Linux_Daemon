#include "freebee8.h"

int lockfile(int fd) {
    struct flock fl;
    fl.l_type = F_WRLCK;
    fl.l_start = 0;
    fl.l_whence = SEEK_SET;
    fl.l_len = 0;
    return(fcntl(fd, F_SETLK, &fl));
}

int already_running(void) {
    int fd;
    char buf[16];

    fd = open(LOCKFILE, O_RDWR|O_CREAT, LOCKMODE);

    if(fd < 0) {
        syslog(LOG_ERR, "open %s: %s", LOCKFILE, strerror(errno));
        exit(1);
    }

    if (lockfile(fd) < 0) {
        if (errno == EACCES || errno == EAGAIN) {
            close(fd);
            return(1);
        }
        syslog(LOG_ERR, "lockfile %s: %s", LOCKFILE, strerror(errno));
        exit(1);
    }
    ftruncate(fd, 0);
    sprintf(buf, "%ld", (long)getpid());
    write(fd, buf, strlen(buf)+1);
    return 0;
}

void demonize(const char *cmd) {    
    int                 i, fd0, fd1, fd2;
    pid_t               pid;
    struct rlimit       rl;
    struct sigaction    sa;

    umask(0);

    if(getrlimit(RLIMIT_NOFILE, &rl) < 0)
		syslog(LOG_ERR, "getrlimit");

    if((pid = fork()) < 0) 
		syslog(LOG_ERR, "fork1");  
    else if (pid !=0) 
        exit(0);

    if (setsid() == -1)
		syslog(LOG_ERR, "setsid");

    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if ((sigaction(SIGHUP, &sa, NULL)) < 0 ) 
		syslog(LOG_ERR, "sigaction SIGHUP");

    if ((fork()) < 0) 
		syslog(LOG_ERR, "fork2");
 
    else if (pid !=0) 
		exit(0);

    if (chdir("/") < 0) 
		syslog(LOG_ERR, "chdir /");

    if (rl.rlim_max == RLIM_INFINITY) 
        rl.rlim_max = 1024;
    for (i=0; i < rl.rlim_max; i++) 
        close(i);    

    fd0 = open("/dev/null", O_RDWR);
    fd1 = dup(0);
    fd2 = dup(0);

    openlog(cmd, LOG_CONS, LOG_DAEMON);
    if (fd0 != 0 || fd1 != 1 || fd2 != 2) {
        syslog(LOG_ERR, "%d %d %d", fd0, fd1, fd2);
        exit(1);
    }

    setpgrp();
}

void reread(void) {
    FILE *fd;
    int pid;
    syslog(LOG_DAEMON, "user: %s", getlogin());
    if ((fd = fopen("/var/run/freebee8.pid", "r")) == NULL) {
    	syslog(LOG_ERR, "fopen /var/run/freebee8.pid");
    	exit(1);
  	}
    fscanf(fd, "%d", &pid);
    fclose(fd);
    syslog(LOG_INFO, "pid: %d", pid);
}

void *thr_fn(void *arg) {
	syslog(LOG_INFO, "pthid=%d", getpid());
	int err, signo;
	for (;;) {
		err = sigwait(&mask, &signo);
		if (err != 0){
		  syslog(LOG_ERR, "sigwait");
		  exit(1);
		}
		if (signo == SIGHUP){
		  syslog(LOG_INFO, "catch SIGHUP getlogin=%s", getlogin());
		  reread();
		  break;
		}
		else if (signo == SIGTERM){
		  syslog(LOG_INFO, "catch SIGTERM");
		  exit(0);
		}
		else {
		  syslog(LOG_INFO, "catch signal %d\n", signo);
		  break;
		}
	}
	return 0;
}


int main(int argc, char *argv[]) {
    char                *cmd;
    struct sigaction    sa;    
    struct tm           *cur_time;
    time_t 				t;
    char buf[64];
	int err;
	pthread_t pthid;

    cmd = "freebee8";

    demonize(cmd);

    if(already_running()) {
        syslog(LOG_ERR, "already_running");
        exit(1);
    }
	sa.sa_handler = SIG_DFL;
	if (sigemptyset(&sa.sa_mask) == -1) {
		syslog(LOG_ERR, "sigemptyset");
		exit(1);
	}
	sa.sa_flags = 0;
	if (sigaction(SIGHUP, &sa, NULL) == -1){
		syslog(LOG_ERR, "%s: sigaction SIGHUP", cmd);
		exit(1);
	}
	if (sigfillset(&mask) == -1){
		syslog(LOG_ERR, "sigfillset");
		exit(1);
	}
	if ((err = pthread_sigmask(SIG_BLOCK, &mask, NULL)) == -1) {
		syslog(LOG_ERR, "SIG_BLOCK %d", err);
		exit(1);
	}
	if ((err = pthread_create(&pthid, NULL, thr_fn, NULL)) == -1){
		syslog(LOG_ERR, "pthread_create %d", err);
		exit(1);
	}
    long int ttime;
    while (1){
        ttime = time(NULL);
        syslog(LOG_INFO, "time: %s\n", ctime(&ttime));
        sleep(30);
    }

    exit(0);
}

