### fuse-add
Creates a new FUSE mount.

Usage: `fuse-add [--name=name] [--disabled] [--transient] [--read-only] [--integrity] localPath remotePath`
<pre>
Mounts are automatically enabled after being added, making the chosen MEGA folder accessible within the local filesystem.
When a mount is disabled, its configuration will be saved, but the cloud folder will not be mounted locally (see fuse-disable).
Mounts are persisted after restarts and writable by default. You may change these and other options of a FUSE mount with fuse-config.
Use fuse-show to display the list of mounts.

Parameters:
 localPath    [unix only] Specifies where the files contained by remotePath should be visible on the local filesystem.
 remotePath   Specifies what directory (or share) should be exposed on the local filesystem.

Options:
 --name=name  A user friendly name which the mount can be identified by. If not provided, the display name
              of the entity specified by remotePath will be used. If remotePath specifies the entire cloud
              drive, the mount's name will be "MEGA". If remotePath specifies the rubbish bin, the mount's
              name will be "MEGA Rubbish".
 --read-only  Specifies that the mount should be read-only. Otherwise, the mount is writable.
 --integrity  Specifies that the mount should be in integrity mode. A file is then read or written only after it has
              been downloaded in full and checked against the checksum held in its key, the way "get" checks a
              download. A file that fails the check cannot be read or written through the mount, and is
              downloaded again on the next try. Files with changes not uploaded yet are not checked.
              Otherwise, files are read as they download and are not checked, except files that look like
              programs, installers, libraries or scripts (for example .exe, .msi, .dll, .sh, .py or .dmg),
              which are always checked.
 --transient  Specifies that the mount should be transient, meaning it will be lost on restart.
              Otherwise, the mount is persistent, meaning it will remain across on restarts.
 --disabled   Specifies that the mount should not enabled after being added, and must be enabled manually. See fuse-enable.
              If this option is passed, the mount will not be automatically enabled at startup.

Disclaimer:
    - Files are downloaded as you read them. A file does not have to be complete before it can be opened, and only the parts you read are kept on disk.
    - That content is kept in a local cache in the MEGAcmd configuration folder, shared with webdav streaming. Make sure you have enough available space in your hard drive. The cache is cleaned up on a timer: see the file_service_reclaim_* keys of "configure" and "help --streaming".
    - File writes are deferred. A file you write in the mount point starts uploading at least 30 seconds after your last write to it, and is in MEGA only once that upload finishes.
    - Stopping the MEGAcmd server is safe, pending uploads resume on the next start. Logging out is not: anything not uploaded yet is discarded.
    - By default, a file read through a mount is not checked against the whole-file checksum the way "get" checks a download, because that check needs the whole file and a mount reads only the parts you use. Files that look like programs, installers, libraries or scripts are always checked. To check every file, use a mount in integrity mode: see "fuse-add --help" and "help --streaming".

FUSE commands are in early BETA. They are not available in macOS. If you experience any issues, please contact support@mega.io.
</pre>
