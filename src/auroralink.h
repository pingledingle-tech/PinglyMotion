/*
 * PinglyMotion - live link to the Aurora viewer
 *
 * Connects to Aurora's LiveMesh (the same local link the Blender add-on
 * uses) and sends the pose of the current frame whenever it changes, so the
 * avatar shows it at once (only to you; nothing is uploaded).
 *
 * LiveMesh protocol (Aurora docs/BLENDER_LIVE.md, "Live poses"):
 *   Aurora writes a new 64-hex session key to <data folder>/blender-live/<port>.token
 *   each time the LiveMesh preview starts and removes it when the preview stops.
 *   PinglyMotion -> the 8 bytes "AURPOS1\n" (a pose tool; the Blender add-on uses AURBLD2)
 *   Aurora    -> one JSON line: hello with "features" (must list "auth",
 *                "auth-mutual" and "pose-bvh" or "pose") and a hex "challenge".
 *                An Aurora without live poses closes the connection without a hello.
 *   then every message from PinglyMotion is a 4-byte little-endian length and
 *   that many bytes of JSON; Aurora answers each one with one JSON line
 *   ({"ok":true} or {"ok":false,"error":"..."}):
 *   PinglyMotion -> {"type":"auth","client":"PinglyMotion x.y","response":"<hex>","nonce":"<hex>"}
 *                response = HMAC-SHA256(key, challenge bytes); the key (32 bytes)
 *                never crosses the socket. nonce = 16 random bytes (hex).
 *   Aurora    -> {"ok":true,"server_proof":"<hex>"}
 *                server_proof = HMAC-SHA256(key, "aurora-hello:" + nonce bytes);
 *                PinglyMotion sends no pose before it has checked this.
 *                A wrong key gets {"ok":false,"error":"unauthorized"} and a close.
 *   PinglyMotion -> {"type":"pose","rotations":{joint:[x,y,z,w]},"positions":{"hip":[x,y,z]}}
 *                when Aurora lists the "pose" feature: quaternions in Second Life's
 *                avatar axes; otherwise
 *   PinglyMotion -> {"type":"pose-bvh","bvh":"HIERARCHY ..."}
 *   PinglyMotion -> length 0 = heartbeat (Aurora closes an idle link after 10 s)
 *   WP-13, when Aurora lists them (our own fork, docs/AURORA_LINK.md):
 *   "pose-read": PinglyMotion -> {"type":"pose-get"}
 *                Aurora    -> {"ok":true,"bvh":"..."}: the pose the user made in
 *                Aurora's Poser, as the Poser's BVH export writes it
 *   "anim":      PinglyMotion -> {"type":"anim","bvh":"...","loop":b,"loop_in":s,"loop_out":s}
 *                the whole animation, played on the avatar by Aurora's own clock;
 *                then {"type":"anim-play","time":s,"playing":b} and {"type":"anim-stop"}
 *   WP-26, when Aurora lists it (our own fork):
 *   "shape-read": PinglyMotion -> {"type":"shape-get"}
 *                Aurora    -> {"ok":true,"xml":"<linden_genepool ...>","left_out":n}: the
 *                user's own avatar as Aurora's Appearance to XML saves it; n worn
 *                items the user may not modify had their sliders left out
 *   WP-32, when Aurora lists it (our own fork):
 *   "pose-target": PinglyMotion -> {"type":"target","target":"animesh"|"avatar"}
 *                Aurora    -> {"ok":true,"name":"..."}: the live poses now go to the
 *                user's own Animesh that Aurora's Poser has open (only on the user's
 *                screen), or {"ok":false,"error":"..."} and they stay on the avatar.
 *                Whole animations ("anim") play on the avatar only, so with the
 *                Animesh as target the timeline sends single poses while it plays.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef AURORALINK_H
#define AURORALINK_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>

class QTcpSocket;

class AuroraLink : public QObject
{
  Q_OBJECT

  public:
    static const quint16 DEFAULT_PORT = 17655;

    explicit AuroraLink(QObject* parent = nullptr);
    ~AuroraLink();

    // gives the pose to send as BVH text; empty when there is nothing to send
    void setPoseSource(std::function<QString()> source);
    // gives the pose as quaternions ({"rotations":...,"positions":...}); used
    // instead of the BVH when Aurora supports the "pose" message
    void setQuaternionSource(std::function<QJsonObject()> source);

    // the whole animation for Aurora's "anim" (WP-13): BVH text as File >
    // Export writes it, and the loop in seconds from the first played frame
    struct WholeAnimation
    {
      QString bvh;
      bool loop=false;
      double loopIn=0.0;
      double loopOut=0.0;
    };
    void setAnimationSource(std::function<WholeAnimation()> source);

    // what this Aurora can do beyond showing poses (its hello lists them)
    bool canReadPose() const;
    bool canPlayAnimations() const;
    // WP-26: this Aurora can send the shape of the user's own avatar
    bool canReadShape() const;

    // WP-32: where the live pose shows: the user's own avatar or the Animesh
    // that Aurora's Poser has open. The choice lasts until PinglyMotion closes
    // and is sent again after every new connection.
    enum class Target { Avatar, Animesh };
    void setTarget(Target target);
    Target target() const;
    // this Aurora can pose a selected Animesh ("pose-target")
    bool canPoseAnimesh() const;
    // Aurora accepted the Animesh: the poses show on it now. Until then the
    // Animesh is asked for again every few seconds (the user may open Aurora's
    // Poser on it later); a refusal is reported once, not at every ask.
    bool animeshLive() const;
    static const int TARGET_RETRY_MS = 3000;
    // the message of the "pose-target" feature, as sent (for the tests)
    static QByteArray targetMessage(Target target);
    // the state line under the target choice in Setup: empty for the avatar; for the
    // Animesh what it waits for, why it cannot, or the Animesh's name once it shows there
    static QString targetText(Target target,bool enabled,bool connected,bool capable,bool live,const QString& name);
    // the same for this link (name: the Animesh's name from the last targetAnswered)
    QString targetText(const QString& name) const;

    // asks Aurora for the pose the user made in its Poser; poseReceived()
    // or errorReceived() answers. Nothing happens when not connected.
    void requestPose();
    // asks Aurora for the shape of the user's own avatar (WP-26); shapeReceived()
    // or errorReceived() answers. Nothing happens when not connected.
    void requestShape();

    // PinglyMotion's timeline (WP-13): playing from this many seconds after
    // the first played frame, or stopped. With "anim", Aurora then plays the
    // whole animation itself and no single poses are sent until it stops.
    void setPlayback(bool playing,double seconds);
    // true while Aurora plays the whole animation
    bool playingInAurora() const;

    // the messages of the "anim" feature, as sent (for the tests)
    static QByteArray animMessage(const WholeAnimation& animation);
    static QByteArray animPlayMessage(double seconds,bool playing);

    // on: keeps trying to connect until Aurora answers, and reconnects when it goes away;
    // port is the one to try first (Aurora's preview may use another one, found by its token file)
    void setEnabled(bool on, quint16 port = DEFAULT_PORT);
    bool enabled() const;
    // true once Aurora has accepted the key, so poses are shown
    bool connected() const;

    // how often the pose is checked for changes, in milliseconds
    void setInterval(int ms);

    // the name Aurora shows in its chat: "PinglyMotion " and the build label.
    // For information only: printable ASCII, at most 64 characters
    static QString clientName(const QString& buildLabel);

    // text that came from the other side, made safe to show: control characters
    // become spaces, white space is simplified, and more than 200 characters are
    // cut after 200 with "..." added (issue 252)
    static QString clipPeerText(const QString& text);

    // the folder where Aurora writes its LiveMesh token files (<port>.token)
    // on this computer; PINGLYMOTION_AURORA_TOKEN_DIR overrides it (for tests)
    static QString tokenFolder();
    // the token file of a port in that folder
    static QString tokenFilePath(quint16 port);
    // the port of the running preview: the given one when its token file is
    // there, otherwise the port of the newest token file; 0 when there is none
    static quint16 findPort(quint16 preferred);
    // reads the key from a token file; empty when missing or invalid
    static QByteArray readKey(const QString& path);
    // HMAC-SHA256 of the challenge with the key, as lower-case hex
    static QByteArray authResponse(const QByteArray& key, const QByteArray& challenge);
    // HMAC-SHA256 of "aurora-hello:" + nonce with the key, as lower-case hex:
    // what Aurora must answer to prove that it knows the key
    static QByteArray serverProof(const QByteArray& key, const QByteArray& nonce);

  signals:
    void connectedChanged(bool connected);
    // something is wrong (shown in the status bar); repeated while it lasts
    void errorReceived(const QString& message);
    // Aurora's answer to requestPose(): the pose as BVH text
    void poseReceived(const QByteArray& bvh);
    // Aurora's answer to requestShape(): the shape XML, and how many worn items
    // Aurora left out because the user may not modify them
    void shapeReceived(const QByteArray& xml,int leftOut);
    // WP-32: Aurora's answer to the target: ok with the Animesh's name (empty
    // for the avatar), or not ok with Aurora's reason (the poses stay on the avatar)
    void targetAnswered(bool ok,const QString& nameOrError);

  private slots:
    void tick();
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void retry();

  private:
    enum class State { Off, WaitHello, WaitAuth, Ready };

    void sendMessage(const QByteArray& json);
    void handleLine(const QByteArray& line);
    void fail(const QString& message);
    void setReady(bool ready);

    // what the message waiting for Aurora's answer was
    enum class Sent { Other, PoseGet, ShapeGet, Target };

    QTcpSocket* m_socket;
    QTimer m_tick;
    QTimer m_retry;
    std::function<QString()> m_source;
    std::function<QJsonObject()> m_quaternionSource;
    quint16 m_port;
    bool m_enabled;
    bool m_connected;
    State m_state;
    // Aurora's hello listed "pose": send quaternions
    bool m_quaternions;
    // the port of this connection (the token file to read)
    quint16 m_connectPort;
    // something came from Aurora on this connection
    bool m_heard;
    // the proof Aurora must send for the random nonce of this connection
    QByteArray m_expectedProof;
    // a message is on its way and Aurora has not answered yet
    bool m_waiting;
    qint64 m_lastMessage;
    QString m_lastSent;
    QByteArray m_buffer;
    // WP-13: Aurora's hello listed "pose-read" / "anim"
    bool m_canReadPose=false;
    bool m_canPlayAnim=false;
    bool m_canReadShape=false;
    // WP-32: Aurora's hello listed "pose-target"; the chosen target; Aurora took the Animesh
    bool m_canTarget=false;
    Target m_target=Target::Avatar;
    bool m_animeshLive=false;
    // when the target was last asked for, and Aurora's last refusal (shown once)
    qint64 m_lastTargetAsk=0;
    QString m_lastRefusal;
    void queueTarget();
    std::function<WholeAnimation()> m_animSource;
    // messages that go before the next pose, oldest first
    QList<QPair<QByteArray,Sent>> m_outbox;
    Sent m_sent=Sent::Other;
    // the whole animation is loaded and playing in Aurora
    bool m_animActive=false;
};

#endif
