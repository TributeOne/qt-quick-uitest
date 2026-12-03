// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// What a scenario's body gets: steps, bounded waits, and the helpers that
// find items by objectName, click, tap, drag, type and press keys. Created by the
// runner, one per scenario.
//
// Everything here fails by throwing: step() records the failure with a
// picture and throws again, so the scenario stops and the run goes on with
// the next scenario.
QtObject {
    id: context

    required property ScenarioRunner runner
    // The name of the running scenario.
    required property string scenario
    // Whether a step of this scenario failed (and was recorded).
    property bool failed: false
    // The note of the running step, see note().
    property string stepNote: ""
    // The app's window: what the pictures show and where find() looks.
    readonly property Window window: runner.appWindow

    // An error whose type and message become the failed step's note.
    function failure(type: string, message: string): var {
        const error = new Error(message);
        error.name = type;
        return error;
    }

    // Sets the note of the running step: a short fact, never a token, a
    // code or a credential. The last call in a step wins.
    function note(fact: string) {
        stepNote = fact;
    }

    // Runs body as the step name: times it, takes the picture after it
    // (unless options.screenshot is false) and records it as ok. When body
    // throws, or a QML warning (a binding error, a TypeError, a
    // ReferenceError) was raised while it ran, the step is recorded as
    // failed with a picture and the error's type and short message, or
    // the warning's text, as the note; then it throws, so the scenario stops.
    function step(name: string, body: var, options: var) {
        const picture = !(options && options.screenshot === false);
        stepNote = "";
        runner.recorder.beginStep();
        const started = Date.now();
        let error = null;
        try {
            body();
        } catch (thrown) {
            error = thrown;
        }
        const warnings = runner.recorder.takeWarnings();
        if (error === null && warnings.length > 0)
            error = failure("QmlWarning", runner.warningsText(warnings));
        const ms = Date.now() - started;
        if (error !== null) {
            failed = true;
            // The note keeps only the message; the place goes to the log.
            console.info("step " + scenario + "/" + name + " failed: " + runner.logTextOf(error));
            runner.recorder.record(scenario, name, "failed", ms, runner.noteOfError(error), window);
            throw error;
        }
        runner.recorder.record(scenario, name, "ok", ms, stepNote, picture ? window : null);
    }

    // Records the step name as skipped with reason as its note, without a
    // picture: a check the run cannot make, while the scenario goes on.
    function skip(name: string, reason: string) {
        runner.recorder.record(scenario, name, "skipped", 0, reason, null);
    }

    // Fails the step unless condition holds; what says what was expected.
    function check(condition: bool, what: string) {
        if (!condition)
            throw failure("CheckFailed", what);
    }

    // Fails the step unless actual equals expected (===); what names the
    // value.
    function equal(actual: var, expected: var, what: string) {
        if (actual !== expected)
            throw failure("CheckFailed", what + ": expected " + JSON.stringify(expected) + ", got " + JSON.stringify(actual));
    }

    // The milliseconds a wait may take: timeout when it is a number from 0
    // on, else runner.waitTimeout (undefined, null, NaN, a negative number,
    // anything that is no number).
    function limitOf(timeout: var): real {
        return typeof timeout === "number" && isFinite(timeout) && timeout >= 0 ? timeout : runner.waitTimeout;
    }

    // Waits until condition() holds, checking every runner.waitInterval
    // ms, at most timeout ms (limitOf: runner.waitTimeout by default);
    // then fails the step with "Not <what> after <n> ms".
    function waitUntil(condition: var, what: string, timeout: var) {
        const limit = limitOf(timeout);
        const started = Date.now();
        while (!condition()) {
            if (Date.now() - started >= limit)
                throw failure("WaitTimeout", "Not " + what + " after " + limit + " ms");
            runner.wait(runner.waitInterval);
        }
    }

    // Lets ms of real time pass while the app goes on (an animation runs
    // to its end).
    function waitFor(ms: int) {
        runner.wait(ms);
    }

    // The item named objectName under parent (the app's window by
    // default): the first one that shows, else the first one; null for
    // none.
    function findOrNull(objectName: string, parent: var): var {
        return runner.recorder.find(parent === undefined ? window : parent, objectName);
    }

    // As findOrNull(), but a missing item fails the step.
    function find(objectName: string, parent: var): var {
        const found = findOrNull(objectName, parent);
        if (found === null)
            throw failure("NotFound", "No item named " + objectName);
        return found;
    }

    // Every item named objectName under parent (list rows, say).
    function findAll(objectName: string, parent: var): var {
        return runner.recorder.findAll(parent === undefined ? window : parent, objectName);
    }

    // Whether a visible item named objectName is there.
    function shows(objectName: string, parent: var): bool {
        const found = findOrNull(objectName, parent);
        return found !== null && found.visible !== false;
    }

    // Waits (as waitUntil) until an item named objectName exists and is
    // visible, and returns it.
    function waitFound(objectName: string, timeout: var, parent: var): var {
        waitUntil(() => shows(objectName, parent), "found: item named " + objectName, timeout);
        return findOrNull(objectName, parent);
    }

    // Waits (as waitUntil) until no visible item named objectName is left.
    function waitGone(objectName: string, timeout: var, parent: var) {
        waitUntil(() => !shows(objectName, parent), "gone: item named " + objectName, timeout);
    }

    // The item of target, an item or the objectName of one, when a pointer
    // can reach it: visible, enabled and with a size. Anything else fails
    // the step as type; verb says what was to be done with it.
    function reachable(target: var, type: string, verb: string): var {
        const item = typeof target === "string" ? find(target) : target;
        if (!item)
            throw failure(type, "Nothing to " + verb);
        const name = item.objectName ? item.objectName : "the item";
        if (!item.visible)
            throw failure(type, name + " is not visible");
        if (!item.enabled)
            throw failure(type, name + " is disabled");
        if (!(item.width > 0 && item.height > 0))
            throw failure(type, name + " has no size");
        return item;
    }

    // Clicks target, an item or the objectName of one, at (x, y) in its
    // own coordinates, its center by default. The next picture shows a
    // cross at the click point.
    function click(target: var, x: var, y: var) {
        const item = reachable(target, "ClickFailed", "click");
        const atX = x === undefined ? item.width / 2 : x;
        const atY = y === undefined ? item.height / 2 : y;
        runner.recorder.clicked(item, atX, atY);
        runner.mouseClick(item, atX, atY);
    }

    // As click(), but with a finger: one touch point pressed and released
    // at (x, y). For an item that listens to touch events only, and for
    // the way a finger's input takes through an item that hears both.
    function tap(target: var, x: var, y: var) {
        const item = reachable(target, "TapFailed", "tap");
        const atX = x === undefined ? item.width / 2 : x;
        const atY = y === undefined ? item.height / 2 : y;
        runner.recorder.clicked(item, atX, atY);
        const touch = runner.touchEvent(item);
        touch.press(0, item, atX, atY).commit();
        touch.release(0, item, atX, atY).commit();
    }

    // Drags over target, an item or the objectName of one: presses at
    // (fromX, fromY) in its own coordinates, moves to (toX, toY) and
    // releases there. Both points are where the target lies when the drag
    // begins. options, all optional:
    //   steps     how many moves the way is cut into (10);
    //   duration  how long the way takes, in milliseconds (300);
    //   touch     true: a finger, false: the mouse (runner.touchInput).
    // The moves are spread over the duration, each with a time of its own:
    // an item that takes a speed from the way and the time between two
    // moves (a flick, a swipe back) sees a drag, not a jump. The next
    // picture shows a cross where the drag began and where it ended.
    function drag(target: var, fromX: real, fromY: real, toX: real, toY: real, options: var) {
        const item = reachable(target, "DragFailed", "drag");
        const steps = options && options.steps > 0 ? Math.round(options.steps) : 10;
        const duration = options && options.duration >= 0 ? options.duration : 300;
        const touch = options && options.touch !== undefined ? options.touch === true : runner.touchInput;
        const pause = Math.max(1, Math.round(duration / steps));
        runner.recorder.clicked(item, fromX, fromY);
        runner.recorder.clicked(item, toX, toY);
        // The way in the window's own coordinates, fixed before the first
        // move: the target may follow the pointer (a page that is swiped
        // away), and a way counted from the target would run away with it.
        const frame = item.Window.contentItem;
        const from = item.mapToItem(frame, fromX, fromY);
        const to = item.mapToItem(frame, toX, toY);
        if (touch)
            dragByTouch(frame, from.x, from.y, to.x, to.y, steps, pause);
        else
            dragByMouse(frame, from.x, from.y, to.x, to.y, steps, pause);
    }

    // A touch event carries the real time, so the drag waits between two
    // moves.
    function dragByTouch(item: Item, fromX: real, fromY: real, toX: real, toY: real, steps: int, pause: int) {
        const touch = runner.touchEvent(item);
        touch.press(0, item, fromX, fromY).commit();
        for (let step = 1; step <= steps; ++step) {
            runner.wait(pause);
            touch.move(0, item, fromX + (toX - fromX) * step / steps, fromY + (toY - fromY) * step / steps).commit();
        }
        touch.release(0, item, toX, toY).commit();
    }

    // Qt Test counts the time of a mouse event itself, from the delay each
    // event is given: waiting beside it would leave the moves a millisecond
    // apart.
    function dragByMouse(item: Item, fromX: real, fromY: real, toX: real, toY: real, steps: int, pause: int) {
        runner.mousePress(item, fromX, fromY);
        for (let step = 1; step <= steps; ++step)
            runner.mouseMove(item, fromX + (toX - fromX) * step / steps, fromY + (toY - fromY) * step / steps, pause, Qt.LeftButton);
        runner.mouseRelease(item, toX, toY);
    }

    // Types text with one key click per character into whatever has the
    // keyboard focus in the app's window. ASCII only: Qt Test maps a
    // character to its key.
    function type(text: string) {
        runner.activate(window);
        for (let index = 0; index < text.length; ++index)
            runner.keyClick(text.charAt(index));
    }

    // Presses and releases the key code (a Qt.Key_* value) with modifiers.
    function key(code: int, modifiers: var) {
        runner.activate(window);
        runner.keyClick(code, modifiers === undefined ? Qt.NoModifier : modifiers);
    }

    // Types a shortcut: a StandardKey value or a string such as "Ctrl+A".
    function keySequence(sequence: var) {
        runner.activate(window);
        runner.keySequence(sequence);
    }
}
