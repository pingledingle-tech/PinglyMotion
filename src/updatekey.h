/*
 * PinglyMotion - the public key that signs the program's updates
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UPDATEKEY_H
#define UPDATEKEY_H

// The Ed25519 public key (32 bytes, 64 hex digits) whose private half signs the
// update manifest of every release (docs/RELEASE_SIGNING.md). Empty until the
// project owner has made the key pair: then the program never installs an update
// by itself and only offers the download page.
// Only the public key is here. The private key is never in the repository.
#define PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX ""

#endif
