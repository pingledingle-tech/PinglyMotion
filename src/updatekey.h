/*
 * PinglyMotion - the public key that signs the program's updates
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UPDATEKEY_H
#define UPDATEKEY_H

// The Ed25519 public key (32 bytes, 64 hex digits) whose private half signs the
// update manifest of every release (docs/RELEASE_SIGNING.md). Set by the
// project owner on 29 Nov 2026. If it is ever empty, the program never installs an update
// by itself and only offers the download page.
// Only the public key is here. The private key is never in the repository.
#define PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX "254386da7c7f8c6aefb458d2fe39e2873cd83fb16482bc16a6bb7dc0db6051cb"

#endif
