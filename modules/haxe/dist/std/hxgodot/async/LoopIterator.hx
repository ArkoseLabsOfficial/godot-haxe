package hxgodot.async;

abstract LoopIterator<T>(Iterator<T>) from Iterator<T> {
	@:from public static inline function fromIterable<T>(iterable:Iterable<T>):LoopIterator<T> {
		return iterable.iterator();
	}

	public inline function hasNext():Bool {
		return this.hasNext();
	}

	public inline function next():T {
		return this.next();
	}
}